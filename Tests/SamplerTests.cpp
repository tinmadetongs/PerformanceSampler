#include "MidiMapping.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace sampler;

namespace
{
void check(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void lengthsAndExactLimits()
{
    Engine engine;
    engine.setMode(Mode::write);
    for (const auto mode : {Memory::seconds4, Memory::seconds8, Memory::seconds12})
    {
        check(engine.setMemory(mode, true), "Change memory");
        const auto perBank = static_cast<std::size_t>(static_cast<int>(mode) / 4) * 33000;
        for (unsigned mask = 0; mask < 16; ++mask)
        {
            std::size_t count = 0;
            for (std::size_t bank = 0; bank < bankCount; ++bank)
            {
                const bool enable = ((mask >> bank) & 1U) != 0;
                if (enable != engine.isSelected(bank))
                    engine.toggleBank(bank);
                count += enable;
            }
            const auto limit = count * perBank;
            check(engine.selectedCapacity() == limit, "Capacity for bank mask");
            engine.pressTransport();
            if (limit == 0)
            {
                check(engine.state() == State::idle, "Reject empty selection");
                continue;
            }
            for (std::size_t frame = 1; frame < limit; ++frame)
                engine.recordFrame({});
            check(engine.state() == State::recording, "Recording one frame before limit");
            engine.recordFrame({});
            check(engine.state() == State::idle, "Stop at exact frame limit");
            for (std::size_t bank = 0; bank < bankCount; ++bank)
                if (engine.isSelected(bank))
                    check(engine.banks()[bank].length == perBank, "Full bank length");
        }
    }
}

void partitionAndPlayback()
{
    Engine engine;
    engine.setMode(Mode::write);
    engine.toggleBank(1);
    engine.pressTransport();
    engine.recordFrame({0.75f, 0.0f});
    engine.pressTransport();
    const auto original = engine.banks()[1].take;
    engine.toggleBank(1);
    engine.toggleBank(0);
    engine.toggleBank(2);
    engine.toggleBank(3);
    engine.pressTransport();
    engine.toggleBank(1);
    check(!engine.isSelected(1), "Lock selection during recording");
    for (int frame = 1; frame <= 7; ++frame)
        engine.recordFrame({frame / 16.0f, -frame / 16.0f});
    check(!engine.setMemory(Memory::seconds8, true), "Reject active memory change");
    engine.setMode(Mode::play);
    const auto& banks = engine.banks();
    check(banks[0].length == 3 && banks[2].length == 2 && banks[3].length == 2,
          "Deterministic remainder distribution");
    check(banks[0].take == banks[2].take && banks[2].takeOffset == 3
          && banks[3].takeOffset == 5, "Take metadata");
    check(banks[1].length == 1 && banks[1].take == original, "Preserve unselected bank");
    engine.pressTransport();
    for (int frame = 1; frame <= 7; ++frame)
    {
        const auto sample = engine.nextFrame(sampleRate);
        check(sample.left == frame / 16.0f && sample.right == -frame / 16.0f,
              "Continuous stereo playback through split banks");
    }
    check(engine.state() == State::idle, "One-shot stop");
    engine.toggleBank(0);
    engine.toggleBank(3);
    engine.pressTransport();
    check(engine.nextFrame(sampleRate).left == 0.25f, "Play an individual section");
    engine.toggleBank(1);
    check(engine.nextFrame(sampleRate).left == 5 / 16.0f, "Keep active playback selection");
    engine.pressTransport();
    check(engine.nextFrame(sampleRate).left == 0.75f, "Independent take plays in bank order");
    check(engine.nextFrame(sampleRate).left == 0.25f, "Advance to the next selected bank");
    check(engine.nextFrame(sampleRate).left == 5 / 16.0f, "Finish second bank");
    check(!engine.setMemory(Memory::seconds8), "Require destructive confirmation");
    check(engine.setMemory(Memory::seconds8, true) && engine.banks()[0].length == 0,
          "Confirm destructive memory change");
}

void transportAndPitch()
{
    Engine engine;
    engine.toggleBank(0);
    engine.toggleBank(1);
    engine.setMode(Mode::write);
    engine.setSpeed(0.5);
    engine.pressTransport();
    engine.setSpeed(1.0);
    for (int frame = 1; frame <= 4; ++frame)
        engine.recordFrame({frame / 8.0f, 0});
    engine.setMode(Mode::play);
    engine.pressTransport();
    check(engine.nextFrame(sampleRate).left == 0.125f, "Pitch starts at the first frame");
    check(engine.nextFrame(sampleRate).left == 0.375f, "Per-take speed reference stays fixed");
    engine.setSpeed(0.5);
    engine.pressTransport();
    engine.nextFrame(sampleRate);
    engine.pressTransport();
    check(engine.nextFrame(sampleRate).left == 0.125f, "One-shot retriggers");

    engine.setTrigger(Trigger::repeatTrigger);
    check(engine.state() == State::idle, "Changing trigger stops playback");
    engine.pressTransport();
    for (int frame = 0; frame < 4; ++frame)
        engine.nextFrame(sampleRate);
    check(engine.nextFrame(sampleRate).left == 0.125f, "Retrigger loop wraps");
    engine.pressTransport();
    check(engine.nextFrame(sampleRate).left == 0.125f, "Retrigger loop restarts immediately");
    engine.setTrigger(Trigger::repeat);
    engine.pressTransport();
    check(engine.state() == State::playing, "Toggle loop starts");
    engine.pressTransport();
    check(engine.state() == State::idle, "Toggle loop stops");
    engine.pressTransport();
    engine.setVolume(0.0f);
    check(engine.nextFrame(sampleRate).left == 0.0f, "Minimum volume is silent");
    engine.setVolume(0.5f);
    check(engine.nextFrame(sampleRate).left == 0.0625f, "Volume follows the fader curve");

    engine.setMode(Mode::write);
    engine.pressTransport();
    engine.recordFrame({0.75f, -0.5f});
    engine.pressTransport();
    check(engine.banks()[0].length == 1 && engine.banks()[1].length == 0,
          "Replacement clears superseded bank sections");
    engine.setMode(Mode::play);
    engine.setVolume(1.0f);
    engine.pressTransport();
    check(engine.nextFrame(sampleRate).right == -0.5f, "Playback gain does not affect recorded data");
}

void fractionalBoundary()
{
    Engine engine;
    engine.toggleBank(0);
    engine.toggleBank(1);
    engine.setMode(Mode::write);
    engine.pressTransport();
    engine.recordFrame({0.0f, 0.0f});
    engine.recordFrame({0.5f, -0.5f});
    engine.setMode(Mode::play);
    engine.pressTransport();
    const auto first = engine.nextFrame(66000);
    const auto between = engine.nextFrame(66000);
    check(first.left == 0.0f && between.left == 0.25f && between.right == -0.25f,
          "Interpolation across a same-take bank boundary");
}
void recordFourChops(Engine& engine)
{
    engine.setMode(Mode::write);
    for (std::size_t bank = 0; bank < bankCount; ++bank)
        engine.toggleBank(bank);
    engine.pressTransport();
    for (int frame = 1; frame <= 8; ++frame)
        engine.recordFrame({frame / 16.0f, 0.0f});
    engine.setMode(Mode::play);
}

void liveLoopSelection()
{
    for (const auto mode : {Trigger::repeat, Trigger::repeatTrigger})
    {
        Engine engine;
        recordFourChops(engine);
        engine.setTrigger(mode);
        engine.pressTransport();
        const auto expect = [&](int frame) {
            check(engine.nextFrame(sampleRate).left == frame / 16.0f, "Unexpected live cycle frame");
        };

        expect(1);
        engine.toggleBank(1);
        engine.toggleBank(2);
        for (int frame = 2; frame <= 8; ++frame)
            expect(frame);
        for (const auto frame : {1, 2, 7, 8})
            expect(frame);

        expect(1);
        engine.toggleBank(0);
        for (const auto frame : {2, 7, 8, 7, 8, 7})
            expect(frame);
        engine.toggleBank(3);
        check(engine.state() == State::playing, "Finish the active bank after deselecting all");
        expect(8);
        check(engine.state() == State::idle, "All banks off stops at the bank boundary");
        expect(0);
    }
}

void quantizedStopAndFractionalSwitch()
{
    Engine engine;
    recordFourChops(engine);
    engine.setTrigger(Trigger::repeat);
    engine.pressTransport();
    engine.nextFrame(sampleRate);
    for (std::size_t bank = 0; bank < bankCount; ++bank)
        engine.toggleBank(bank);
    check(engine.nextFrame(sampleRate).left == 2 / 16.0f, "Stop preserves remaining frame in A");
    check(engine.state() == State::idle, "All-off waits for A, not the four-bank cycle");

    engine.toggleBank(0);
    engine.pressTransport();
    engine.toggleBank(0);
    engine.toggleBank(1);
    check(engine.nextFrame(sampleRate).left == 1 / 16.0f, "Active A continues after pending stop is canceled");
    check(engine.nextFrame(sampleRate).left == 2 / 16.0f, "A completes before B takes over");
    check(engine.nextFrame(sampleRate).left == 3 / 16.0f, "B starts at the cycle boundary");

    engine.pressTransport();
    engine.setTrigger(Trigger::repeatTrigger);
    for (const auto bank : {0, 2, 3})
        engine.toggleBank(bank);
    engine.pressTransport();
    engine.toggleBank(1);
    engine.toggleBank(2);
    constexpr double deviceRate = 26400.0;
    for (int frame = 0; frame < 7; ++frame)
        engine.nextFrame(deviceRate);
    check(engine.nextFrame(deviceRate).left == 1.75f / 16.0f,
          "Changing the loop keeps fractional boundary overshoot");

    engine.toggleBank(0);
    engine.pressTransport();
    check(engine.nextFrame(sampleRate).left == 7 / 16.0f,
          "Manual retrigger uses latest selection immediately");
}

void converterRatesAndFiltering()
{
    InputConverter converter;
    for (const auto rate : {8000, 33000, 44100, 48000, 96000, 192000})
    {
        check(converter.prepare(rate), "Supported rate");
        int frames = 0;
        for (int i = 0; i < rate; ++i)
            converter.push({0.25f, -0.5f}, [&](Frame frame) {
                ++frames;
                check(std::abs(frame.left - 0.25f) < 1e-5f
                      && std::abs(frame.right + 0.5f) < 1e-5f, "DC gain and stereo isolation");
            });
        check(frames == 33000, "Exactly 33,000 output frames for one second");
    }
    check(!converter.prepare(0), "Invalid device rate rejected");
    check(converter.prepare(48000), "Prepare filter test");
    constexpr double pi = 3.14159265358979323846;
    double leftSquared = 0.0;
    double rightSquared = 0.0;
    int measuredFrames = 0;
    for (int i = 0; i < 48000; ++i)
    {
        const auto left = static_cast<float>(std::sin(2.0 * pi * 1000 * i / 48000));
        const auto right = static_cast<float>(std::sin(2.0 * pi * 21000 * i / 48000));
        converter.push({left, right}, [&](Frame frame) {
            if (i < 128)
                return;
            leftSquared += frame.left * frame.left;
            rightSquared += frame.right * frame.right;
            ++measuredFrames;
        });
    }
    check(std::sqrt(leftSquared / measuredFrames) > 0.69, "Filter preserves 1 kHz");
    check(std::sqrt(rightSquared / measuredFrames) < 0.001, "Filter rejects 21 kHz before conversion");
}

void deviceFlow()
{
    AudioSession session;
    check(!session.status().running && !session.submit({CommandKind::transport}), "Start offline");
    session.start(48000);
    const auto send = [&](CommandKind kind, float value = 0) {
        check(session.submit({kind, value}), "Queue device command");
    };
    std::array<float, 257> inputLeft{}, inputRight{}, outputLeft{}, outputRight{};
    inputLeft.fill(0.25f);
    inputRight.fill(-0.5f);
    outputLeft.fill(1.0f);
    outputRight.fill(1.0f);
    const auto run = [&](int frames, bool stereo = true) {
        session.process(inputLeft.data(), stereo ? inputRight.data() : nullptr,
                        outputLeft.data(), outputRight.data(), frames);
    };
    send(CommandKind::mode, static_cast<float>(Mode::write));
    send(CommandKind::bank, 0);
    send(CommandKind::transport);
    run(64, false);
    check(session.status().issue == AudioIssue::stereoInputRequired
          && session.status().transport == State::idle, "Mono input rejected");
    send(CommandKind::transport);
    run(1);
    check(session.status().transport == State::recording && session.status().issue == AudioIssue::none,
          "Stereo input starts a take");
    int inputFrames = 1;
    while (inputFrames < 47999)
    {
        const auto count = std::min(47999 - inputFrames, inputFrames % 257 + 1);
        run(count);
        inputFrames += count;
        check(outputLeft[0] == 0 && outputRight[0] == 0, "No record monitoring");
    }
    check(session.status().transport == State::recording, "Still recording before capacity");
    run(257);
    check(session.status().transport == State::idle && session.status().occupied == 1,
          "Automatic stop inside a processing block");
    check(session.bankMilliseconds()[0] == 1000 && session.bankMilliseconds()[1] == 0,
          "Bank duration reports the stored take and zero for an empty bank");
    send(CommandKind::bank, 0);
    send(CommandKind::bank, 1);
    send(CommandKind::transport);
    run(111);
    session.stop();
    check(!session.status().running && session.status().occupied == 3
          && session.status().transport == State::idle, "Device stop finalizes the short take");
    session.start(44100);
    send(CommandKind::bank, 1);
    send(CommandKind::bank, 0);
    send(CommandKind::mode, static_cast<float>(Mode::play));
    send(CommandKind::transport);
    run(127, false);
    check(session.status().transport == State::playing && outputLeft[0] == 0.0f
          && outputLeft[126] == 0.25f && outputRight[126] == -0.5f,
          "Restart preserves stereo samples and ramps in output-only playback");
    int outputFrames = 127;
    while (outputFrames < 44100)
    {
        const auto count = std::min(44100 - outputFrames, 257);
        run(count, false);
        outputFrames += count;
    }
    check(session.status().transport == State::idle, "One second of playback after rate change");
    run(100);
    check(outputLeft[0] == 0.25f && outputLeft[99] == 0 && outputRight[99] == 0,
          "Natural finish ramps out and idle output is silent despite active input");

    send(CommandKind::bank, 2);
    session.stop();
    session.start(48000);
    run(32);
    check(session.status().selection == 1, "Old device commands are ignored after restart");
}

void metersProgressAndTransitions()
{
    AudioSession session;
    session.start(33000);
    const auto send = [&](CommandKind kind, float value = 0) {
        check(session.submit({kind, value}), "Queue telemetry test command");
    };
    std::array<float, 1024> left{}, right{}, outLeft{}, outRight{};
    left.fill(0.25f);
    right.fill(-0.5f);
    const auto run = [&](int frames) {
        session.process(left.data(), right.data(), outLeft.data(), outRight.data(), frames);
    };
    const auto near = [](double actual, double expected) {
        return std::abs(actual - expected) < 2e-5;
    };

    send(CommandKind::mode, static_cast<float>(Mode::write));
    send(CommandKind::bank, 0);
    send(CommandKind::bank, 1);
    send(CommandKind::transport);
    run(1024);
    check(near(session.status().progress, 1024.0 / 66000.0),
          "Recording progress is based on captured frames and selected capacity");
    const auto input = session.levels();
    check(near(input.input.left, 0.25) && near(input.input.right, 0.5)
          && input.output.left == 0.0f && input.output.right == 0.0f,
          "Input peaks are stereo and do not appear in playback meters");
    run(1024);

    send(CommandKind::mode, static_cast<float>(Mode::play));
    send(CommandKind::trigger, static_cast<float>(Trigger::repeatTrigger));
    send(CommandKind::transport);
    run(100);
    check(outLeft[0] == 0.0f && outLeft[10] > 0.0f && outLeft[90] == 0.25f,
          "Transition ramps in while playback advances");
    check(near(session.status().progress, 100.0 / 2048.0)
          && session.status().playingBank == 0, "Playback progress tracks source frames");
    check(near(session.levels().output.left, 0.25) && near(session.levels().output.right, 0.5),
          "Playback peaks show both rendered channels");

    send(CommandKind::volume, 0.0f);
    run(300);
    check(outLeft[0] > 0.24f && outLeft[100] > 0.0f && outLeft[299] == 0.0f,
          "Volume moves smoothly to silence");
    send(CommandKind::volume, 1.0f);
    send(CommandKind::speed, 0.5f);
    run(265);
    const auto progress = session.status().progress * 2048.0;
    check(progress > 580.0 && progress < 620.0, "Speed approaches its new value over multiple frames");
    run(100);
    check(near(session.status().progress - progress / 2048.0, 50.0 / 2048.0),
          "Playback reaches the new speed");

    send(CommandKind::transport);
    run(1);
    check(outLeft[0] == 0.25f && near(session.status().progress, 0.5 / 2048.0),
          "Retrigger starts immediately and preserves amplitude at its boundary");
    run(100);
    send(CommandKind::trigger, static_cast<float>(Trigger::repeat));
    run(100);
    check(session.status().transport == State::idle && session.status().progress == 0.0
          && outLeft[0] == 0.25f && outLeft[99] == 0.0f, "Stop ramps out without delaying transport");
    session.stop();
    check(session.levels().input.left == 0.0f && session.levels().output.right == 0.0f,
          "Device shutdown clears levels");
}

void midiMappingAndFeedback()
{
    using namespace sampler::midi;
    const auto transport = decode(0x90, pad(1, 5), 64, true);
    check(transport && transport->command.kind == CommandKind::transport, "Launchpad transport pad");
    check(!decode(0x90, 15, 0, true) && !decode(0x80, 15, 64, true)
          && !decode(0xa0, 15, 64, true), "Release and aftertouch are ignored");
    const auto bankD = decode(0x90, 76, 127, true);
    check(bankD && bankD->command.kind == CommandKind::bank && bankD->command.value == 3.0f,
          "Launchpad bank D coordinate");
    check(!decode(0xb0, samplerPageButton, 127, true) && !decode(0xb0, tapePageButton, 127, true)
          && !decode(0x9f, transportPad, 127, false), "Page selectors and TapeDAW channel stay out of sampler actions");
    const auto memory = decode(0xb0, 96, 127, true);
    const auto confirm = decode(0xb0, confirmButton, 127, true);
    const auto cancel = decode(0xb0, cancelButton, 127, true);
    check(memory && memory->action == Action::requestMemory && memory->command.value == 12.0f
          && confirm && confirm->action == Action::confirm && cancel && cancel->action == Action::cancel
          && !decode(0xb0, cancelButton, 0, true), "Right edge confirmation and release");
    const auto speed = decode(0x90, 81, 17, true);
    const auto volume = decode(0x90, 18, 76, true);
    check(speed && speed->command.kind == CommandKind::speed && speed->command.value == 1.0f
          && volume && volume->command.kind == CommandKind::volume && volume->command.value == 0.0f,
          "Launchpad pad fader endpoints");
    const auto generic = decode(0xb3, 21, 0, false);
    check(generic && generic->command.value == 0.0f && !decode(0xb3, 92, 127, false),
          "Generic fader accepts zero and generic buttons take notes");

    AudioStatus state;
    state.mode = Mode::play;
    state.running = true;
    state.occupied = 0b0110;
    state.selection = 0b0010;
    state.transport = State::playing;
    state.playingBank = 1;
    state.progress = 0.5;
    state.volume = 0.0f;
    const auto frame = lightsFor(state, false, false, State::idle);
    check(frame[54] == frame[transportPad] && !(frame[54] == frame[55]),
          "Current bank and transport share playback colour");
    check(frame[32] == frame[34] && !(frame[34] == frame[35]), "Half-filled progress LEDs");
    const auto full = lightsPacket(frame, nullptr);
    check(full.size == 411 && full.data[0] == 0 && full.data[4] == 0x0c
          && full.data[5] == 0x03 && full.data[6] == 3 && full.data[7] == 11,
          "Full RGB SysEx packet");
    check(lightsPacket(frame, &frame).size == 6, "Unchanged LEDs need no transmission");
    auto altered = frame;
    altered[97] = {10, 20, 30};
    const auto delta = lightsPacket(altered, &frame);
    check(delta.size == 11 && delta.data[7] == 97 && delta.data[10] == 30,
          "LED delta addresses one pad");
}

void reuseTakeSlots()
{
    Engine engine;
    engine.setMode(Mode::write);
    for (int iteration = 0; iteration < 24; ++iteration)
    {
        const auto target = static_cast<std::size_t>(iteration) % bankCount;
        for (std::size_t index = 0; index < bankCount; ++index)
            if (engine.isSelected(index) != (index == target))
                engine.toggleBank(index);
        engine.pressTransport();
        engine.recordFrame({(iteration + 1) / 32.0f, 0.0f});
        engine.pressTransport();
    }
    for (std::size_t index = 0; index < bankCount; ++index)
        if (!engine.isSelected(index))
            engine.toggleBank(index);
    engine.setMode(Mode::play);
    engine.pressTransport();
    for (int iteration = 20; iteration < 24; ++iteration)
        check(engine.nextFrame(sampleRate).left == (iteration + 1) / 32.0f,
              "Reused take slots preserve other banks");
}

}

int main()
{
    check(Engine::quantize(-2) == -2048 && Engine::quantize(2) == 2047, "12-bit clipping");
    check(Engine::quantize(0.5f) == 1024 && Engine::quantize(-0.5f) == -1024, "Signed PCM");
    check(Engine::quantize(std::numeric_limits<float>::quiet_NaN()) == 0, "NaN maps to silence");
    lengthsAndExactLimits();
    partitionAndPlayback();
    transportAndPitch();
    fractionalBoundary();
    liveLoopSelection();
    quantizedStopAndFractionalSwitch();
    converterRatesAndFiltering();
    deviceFlow();
    metersProgressAndTransitions();
    reuseTakeSlots();
    midiMappingAndFeedback();
    std::cout << "Sampler core checks passed\n";
}
