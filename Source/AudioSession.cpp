#include "AudioSession.h"

#include <algorithm>
#include <cmath>

namespace sampler
{
namespace
{
constexpr double faderSeconds = 0.008;
constexpr double transitionSeconds = 0.002;
constexpr unsigned levelScale = 65535U;

float moveTowards(float current, float target, float maxStep) noexcept
{
    return current + std::clamp(target - current, -maxStep, maxStep);
}

float peak(float sample) noexcept
{
    return std::isfinite(sample) ? std::min(std::abs(sample), 1.0f) : 0.0f;
}

std::uint64_t encodeLevel(float level) noexcept
{
    return static_cast<std::uint64_t>(level * levelScale + 0.5f);
}

float decodeLevel(std::uint64_t packed, unsigned shift) noexcept
{
    return static_cast<float>((packed >> shift) & levelScale) / levelScale;
}

bool isValid(Command command) noexcept
{
    const auto value = command.value;
    switch (command.kind)
    {
        case CommandKind::bank:
            return value >= 0.0f && value < bankCount && std::floor(value) == value;
        case CommandKind::memory:
        case CommandKind::confirmedMemory:
            return value == 4.0f || value == 8.0f || value == 12.0f;
        case CommandKind::mode:
            return value == 0.0f || value == 1.0f;
        case CommandKind::trigger:
            return value == 0.0f || value == 1.0f || value == 2.0f;
        case CommandKind::transport:
            return true;
        case CommandKind::speed:
        case CommandKind::volume:
            return std::isfinite(value);
    }
    return false;
}
}

void AudioSession::start(double sampleRate) noexcept
{
    deviceRate = std::isfinite(sampleRate) && sampleRate >= 8000.0 && sampleRate <= 768000.0
        ? sampleRate : 0.0;
    transitionLength = std::max(1, static_cast<int>(deviceRate * transitionSeconds));
    gainStep = deviceRate > 0.0 ? static_cast<float>(1.0 / (deviceRate * faderSeconds)) : 1.0f;
    currentSpeed = targetSpeed;
    currentGain = targetGain;
    engine.setSpeed(currentSpeed);
    transitionFrames = 0;
    lastOutput = {};
    heldLevels = {};
    publishedLevels.store(0, std::memory_order_release);
    recordingRateSupported = converter.prepare(sampleRate);
    running = true;
    issue = AudioIssue::none;
    stream.fetch_add(1);
    publish();
}

void AudioSession::stop() noexcept
{
    stream.fetch_add(1);
    engine.halt();
    lastOutput = {};
    transitionFrames = 0;
    heldLevels = {};
    publishedLevels.store(0, std::memory_order_release);
    running = false;
    issue = AudioIssue::none;
    publish();
}

bool AudioSession::submit(Command command) noexcept
{
    const auto generation = stream.load();
    if (!status().running || !isValid(command))
        return false;
    const auto write = writeIndex.load(std::memory_order_relaxed);
    const auto next = (write + 1) % queueSize;
    if (next == readIndex.load(std::memory_order_acquire))
        return false;
    commands[write] = {command, generation};
    writeIndex.store(next, std::memory_order_release);
    return true;
}

void AudioSession::apply(Command command, bool stereoInput, bool stereoOutput) noexcept
{
    const auto wasPlaying = engine.state() == State::playing;
    switch (command.kind)
    {
        case CommandKind::bank:
            engine.toggleBank(static_cast<std::size_t>(command.value));
            break;
        case CommandKind::memory:
        case CommandKind::confirmedMemory:
            engine.setMemory(static_cast<Memory>(static_cast<int>(command.value)),
                             command.kind == CommandKind::confirmedMemory);
            break;
        case CommandKind::mode:
            engine.setMode(static_cast<Mode>(static_cast<int>(command.value)));
            break;
        case CommandKind::trigger:
            engine.setTrigger(static_cast<Trigger>(static_cast<int>(command.value)));
            break;
        case CommandKind::speed:
            targetSpeed = std::clamp(command.value, 0.5f, 1.0f);
            if (!wasPlaying)
            {
                currentSpeed = targetSpeed;
                engine.setSpeed(currentSpeed);
            }
            break;
        case CommandKind::volume:
            volumePosition = std::clamp(command.value, 0.0f, 1.0f);
            targetGain = volumePosition * volumePosition;
            if (!wasPlaying && transitionFrames == 0)
                currentGain = targetGain;
            break;
        case CommandKind::transport:
        {
            issue = AudioIssue::none;
            if (engine.currentMode() == Mode::write && engine.state() == State::idle
                && engine.selectedCapacity() != 0)
            {
                if (!stereoInput)
                {
                    issue = AudioIssue::stereoInputRequired;
                    return;
                }
                if (!recordingRateSupported)
                {
                    issue = AudioIssue::unsupportedRate;
                    return;
                }
                converter.reset();
            }
            if (engine.currentMode() == Mode::play && !stereoOutput)
            {
                issue = AudioIssue::stereoOutputRequired;
                return;
            }
            if (!wasPlaying)
            {
                currentSpeed = targetSpeed;
                engine.setSpeed(currentSpeed);
            }
            engine.pressTransport();
            break;
        }
    }
    const auto isPlaying = engine.state() == State::playing;
    if (wasPlaying != isPlaying || (wasPlaying && command.kind == CommandKind::transport))
        startTransition();
}

void AudioSession::startTransition() noexcept
{
    transitionFrom = lastOutput;
    transitionFrames = transitionLength;
}

Frame AudioSession::render() noexcept
{
    const bool wasPlaying = engine.state() == State::playing;
    if (wasPlaying && currentSpeed != targetSpeed)
    {
        currentSpeed = moveTowards(currentSpeed, targetSpeed, 0.5f * gainStep);
        engine.setSpeed(currentSpeed);
    }
    currentGain = moveTowards(currentGain, targetGain, gainStep);
    auto output = engine.nextFrame(deviceRate);
    output.left *= currentGain;
    output.right *= currentGain;
    if (transitionFrames > 0)
    {
        const auto blend = static_cast<float>(transitionFrames--) / transitionLength;
        output.left += blend * (transitionFrom.left - output.left);
        output.right += blend * (transitionFrom.right - output.right);
    }
    lastOutput = output;
    if (wasPlaying && engine.state() != State::playing)
        startTransition();

    return output;
}

void AudioSession::publishLevels(AudioLevels peaks, int frames) noexcept
{
    if (deviceRate <= 0.0 || frames <= 0)
        return;
    // A block peak rises immediately and takes about a quarter second to
    // fall by 20 dB, so the message thread can display brief transients.
    const auto decay = static_cast<float>(std::exp(-9.21 * frames / deviceRate));
    heldLevels.input.left = std::max(peaks.input.left, heldLevels.input.left * decay);
    heldLevels.input.right = std::max(peaks.input.right, heldLevels.input.right * decay);
    heldLevels.output.left = std::max(peaks.output.left, heldLevels.output.left * decay);
    heldLevels.output.right = std::max(peaks.output.right, heldLevels.output.right * decay);
    publishedLevels.store(encodeLevel(heldLevels.input.left)
                        | (encodeLevel(heldLevels.input.right) << 16U)
                        | (encodeLevel(heldLevels.output.left) << 32U)
                        | (encodeLevel(heldLevels.output.right) << 48U), std::memory_order_release);
}

AudioLevels AudioSession::levels() const noexcept
{
    const auto value = publishedLevels.load(std::memory_order_acquire);
    return {{decodeLevel(value, 0), decodeLevel(value, 16)},
            {decodeLevel(value, 32), decodeLevel(value, 48)}};
}

void AudioSession::process(const float* leftIn, const float* rightIn, float* leftOut,
                           float* rightOut, int frames) noexcept
{
    const bool hasInput = leftIn != nullptr && rightIn != nullptr;
    const bool hasOutput = leftOut != nullptr && rightOut != nullptr;
    if ((engine.state() == State::recording && !hasInput)
        || (engine.state() == State::playing && !hasOutput))
    {
        issue = engine.state() == State::recording ? AudioIssue::stereoInputRequired
                                                   : AudioIssue::stereoOutputRequired;
        engine.halt();
    }

    if (!hasOutput)
    {
        lastOutput = {};
        transitionFrames = 0;
    }

    const auto generation = stream.load(std::memory_order_relaxed);
    auto read = readIndex.load(std::memory_order_relaxed);
    const auto end = writeIndex.load(std::memory_order_acquire);
    while (read != end)
    {
        const auto entry = commands[read];
        read = (read + 1) % queueSize;
        if (running && entry.stream == generation)
            apply(entry.command, hasInput, hasOutput);
    }
    readIndex.store(read, std::memory_order_release);

    AudioLevels peaks{};
    for (int i = 0; i < frames; ++i)
    {
        // Read input before writing output in case the backend aliases buffers.
        const Frame input{leftIn != nullptr ? leftIn[i] : 0.0f,
                          rightIn != nullptr ? rightIn[i] : 0.0f};
        peaks.input.left = std::max(peaks.input.left, peak(input.left));
        peaks.input.right = std::max(peaks.input.right, peak(input.right));
        if (engine.state() == State::recording)
            converter.push(input, [this](Frame frame) { engine.recordFrame(frame); });
        const auto output = hasOutput ? render() : Frame{};
        peaks.output.left = std::max(peaks.output.left, peak(output.left));
        peaks.output.right = std::max(peaks.output.right, peak(output.right));
        if (leftOut != nullptr)
            leftOut[i] = output.left;
        if (rightOut != nullptr)
            rightOut[i] = output.right;
    }
    publishLevels(peaks, frames);
    publish();
}

void AudioSession::publish() noexcept
{
    unsigned selection = 0;
    unsigned occupied = 0;
    std::uint64_t lengths = 0;
    for (std::size_t bank = 0; bank < bankCount; ++bank)
    {
        if (engine.isSelected(bank))
            selection |= 1U << bank;
        const auto length = engine.banks()[bank].length;
        if (length != 0)
            occupied |= 1U << bank;
        const auto milliseconds = (length * 1000 + sampleRate / 2) / sampleRate;
        lengths |= static_cast<std::uint64_t>(milliseconds) << (bank * 12);
    }
    publishedBankLengths.store(lengths, std::memory_order_relaxed);
    // Publish related engine controls with one store so the GUI sees one revision.
    published.store(selection | (occupied << 4U)
                    | (static_cast<unsigned>(engine.memory()) << 8U)
                    | (static_cast<unsigned>(engine.currentMode()) << 12U)
                    | (static_cast<unsigned>(engine.currentTrigger()) << 13U)
                    | (static_cast<unsigned>(engine.state()) << 15U)
                    | (static_cast<unsigned>(issue) << 17U)
                    | (static_cast<unsigned>(running) << 19U)
                    | (encodeLevel(static_cast<float>(engine.progress())) << 20U)
                    | (static_cast<std::uint64_t>(engine.playingBank()) << 36U)
                    | (static_cast<std::uint64_t>(targetSpeed * 1000.0f + 0.5f) << 39U)
                    | (static_cast<std::uint64_t>(volumePosition * 1000.0f + 0.5f) << 49U),
                    std::memory_order_release);
}

std::array<unsigned, bankCount> AudioSession::bankMilliseconds() const noexcept
{
    std::array<unsigned, bankCount> lengths{};
    const auto packed = publishedBankLengths.load(std::memory_order_relaxed);
    for (std::size_t bank = 0; bank < bankCount; ++bank)
        lengths[bank] = static_cast<unsigned>((packed >> (bank * 12)) & 4095U);
    return lengths;
}

AudioStatus AudioSession::status() const noexcept
{
    const auto value = published.load(std::memory_order_acquire);
    if (value == 0)
        return {0, 0, Memory::seconds4, Mode::play, Trigger::trigger,
                State::idle, AudioIssue::none, false};

    return {static_cast<unsigned>(value & 15U), static_cast<unsigned>((value >> 4U) & 15U),
            static_cast<Memory>((value >> 8U) & 15U),
            static_cast<Mode>((value >> 12U) & 1U),
            static_cast<Trigger>((value >> 13U) & 3U),
            static_cast<State>((value >> 15U) & 3U),
            static_cast<AudioIssue>((value >> 17U) & 3U),
            ((value >> 19U) & 1U) != 0,
            decodeLevel(value, 20),
            static_cast<std::size_t>((value >> 36U) & 7U),
            static_cast<float>((value >> 39U) & 1023U) / 1000.0f,
            static_cast<float>((value >> 49U) & 1023U) / 1000.0f};
}
}
