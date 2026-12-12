#include "SamplerEngine.h"

#include <algorithm>
#include <cmath>

namespace sampler
{
Engine::Engine() : stored(maxTakeFrames * takeSlots) {}

std::int16_t Engine::quantize(float sample) noexcept
{
    if (std::isnan(sample))
        return 0;
    const auto scaled = std::clamp(sample, -1.0f, 1.0f) * 2048.0f;
    return static_cast<std::int16_t>(std::clamp(std::lround(scaled), -2048L, 2047L));
}

void Engine::toggleBank(std::size_t index) noexcept
{
    if (index < bankCount && transportState != State::recording)
        selected[index] = !selected[index];
}

bool Engine::isSelected(std::size_t index) const noexcept
{
    return index < bankCount && selected[index];
}

std::size_t Engine::selectedCapacity() const noexcept
{
    return std::count(selected.begin(), selected.end(), true) * capacityPerBank(memoryMode);
}

bool Engine::setMemory(Memory value, bool confirmed) noexcept
{
    if (value != Memory::seconds4 && value != Memory::seconds8 && value != Memory::seconds12)
        return false;
    if (value == memoryMode)
        return true;
    if (transportState != State::idle)
        return false;
    const auto occupied = std::any_of(information.begin(), information.end(),
                                      [](const Bank& bank) { return bank.length != 0; });
    if (occupied && !confirmed)
        return false;
    information = {};
    memoryMode = value;
    return true;
}

std::size_t Engine::playingBank() const noexcept
{
    return transportState == State::playing ? active[playBank] : bankCount;
}

double Engine::progress() const noexcept
{
    if (transportState == State::recording)
        return static_cast<double>(writeLength) / writeCapacity;
    if (transportState != State::playing)
        return 0.0;

    double elapsed = position;
    std::size_t total = 0;
    for (std::size_t i = 0; i < activeCount; ++i)
    {
        const auto length = information[active[i]].length;
        total += length;
        if (i < playBank)
            elapsed += length;
    }
    return elapsed / total;
}

void Engine::halt() noexcept
{
    if (transportState == State::recording)
        finalize();
    stop();
}

void Engine::setMode(Mode value) noexcept
{
    if (value == mode)
        return;
    halt();
    mode = value;
}

void Engine::setTrigger(Trigger value) noexcept
{
    if (trigger != value && transportState == State::playing)
        stop();
    trigger = value;
}

void Engine::setSpeed(double value) noexcept
{
    if (std::isfinite(value))
        speed = std::clamp(value, 0.5, 1.0);
}

void Engine::setVolume(float value) noexcept
{
    if (std::isfinite(value))
        volume = std::clamp(value, 0.0f, 1.0f);
}

void Engine::captureSelection() noexcept
{
    activeCount = 0;
    for (std::size_t index = 0; index < bankCount; ++index)
        if (selected[index] && (mode == Mode::write || information[index].length != 0))
            active[activeCount++] = index;
}

void Engine::pressTransport() noexcept
{
    if (transportState == State::recording)
    {
        finalize();
        return;
    }
    if (transportState == State::playing && trigger == Trigger::repeat)
    {
        stop();
        return;
    }

    captureSelection();

    if (activeCount == 0)
    {
        stop();
        return;
    }
    if (mode == Mode::write)
    {
        // Each occupied bank can hold one slot alive. The fifth slot is
        // always free, so publishing a take only changes bank metadata.
        std::array<bool, takeSlots> inUse{};
        for (std::size_t bank = 0; bank < bankCount; ++bank)
            if (information[bank].length != 0)
                inUse[bankSlots[bank]] = true;
        writeSlot = static_cast<std::size_t>(std::find(inUse.begin(), inUse.end(), false)
                                            - inUse.begin());
        writeLength = 0;
        writeCapacity = selectedCapacity();
        referenceSpeed = speed;
        transportState = State::recording;
        return;
    }
    position = 0.0;
    positionError = 0.0;
    playBank = 0;
    transportState = State::playing;
}

void Engine::recordFrame(Frame input) noexcept
{
    if (transportState != State::recording)
        return;
    stored[writeSlot * maxTakeFrames + writeLength++] = {quantize(input.left), quantize(input.right)};
    if (writeLength == writeCapacity)
        finalize();
}

void Engine::finalize() noexcept
{
    if (writeLength == 0)
    {
        stop();
        return;
    }
    const auto sectionLength = writeLength / activeCount;
    const auto remainder = writeLength % activeCount;
    const auto take = ++takeCounter;
    std::size_t offset = 0;
    for (std::size_t section = 0; section < activeCount; ++section)
    {
        const auto index = active[section];
        const auto length = sectionLength + (section < remainder ? 1 : 0);
        bankSlots[index] = writeSlot;
        information[index] = {length, take, offset, referenceSpeed};
        offset += length;
    }
    stop();
}

void Engine::stop() noexcept
{
    transportState = State::idle;
}

PcmFrame Engine::read(std::size_t bank, std::size_t offset) const noexcept
{
    return stored[bankSlots[bank] * maxTakeFrames + information[bank].takeOffset + offset];
}

bool Engine::isContiguous(std::size_t first, std::size_t second) const noexcept
{
    const auto& a = information[first];
    const auto& b = information[second];
    return a.take == b.take && a.takeOffset + a.length == b.takeOffset;
}

Frame Engine::nextFrame(double deviceRate) noexcept
{
    // The accepted range covers desktop audio rates and bounds work per frame.
    if (transportState != State::playing || !std::isfinite(deviceRate)
        || deviceRate < 8000.0 || deviceRate > 768000.0)
        return {};

    const auto bank = active[playBank];
    const auto offset = static_cast<std::size_t>(position);
    const auto current = read(bank, offset);
    auto next = current;
    if (offset + 1 < information[bank].length)
        next = read(bank, offset + 1);
    else if (playBank + 1 < activeCount && isContiguous(bank, active[playBank + 1]))
        next = read(active[playBank + 1], 0);

    const auto fraction = static_cast<float>(position - offset);
    const auto gain = volume * volume / 2048.0f;
    const Frame output{
        (current.left + fraction * (next.left - current.left)) * gain,
        (current.right + fraction * (next.right - current.right)) * gain
    };

    // Carry the remainder in device-frame time, since the next bank may have
    // a different recording reference speed.
    double remaining = 1.0;
    while (remaining > 0.0 && transportState == State::playing)
    {
        const auto& section = information[active[playBank]];
        const auto step = (speed / section.referenceSpeed) * sampleRate / deviceRate;
        // Compensate for fractional additions so long takes do not acquire
        // an extra device frame from accumulated rounding.
        const auto increment = remaining * step - positionError;
        const auto nextPosition = position + increment;
        constexpr double boundaryEpsilon = 1e-9;
        if (nextPosition < section.length - boundaryEpsilon)
        {
            positionError = (nextPosition - position) - increment;
            position = nextPosition;
            break;
        }
        const auto overshoot = nextPosition - section.length;
        remaining = overshoot > boundaryEpsilon ? overshoot / step : 0.0;
        position = 0.0;
        positionError = 0.0;
        // All banks off is a quantized stop at the next active bank boundary.
        if (std::none_of(selected.begin(), selected.end(), [](bool enabled) { return enabled; }))
        {
            stop();
            break;
        }

        if (++playBank == activeCount)
        {
            if (trigger == Trigger::trigger)
            {
                stop();
                break;
            }

            // The current cycle is complete. Start the latest selection on
            // the same timeline, including any fractional boundary overshoot.
            captureSelection();
            playBank = 0;
            if (activeCount == 0)
                stop();
        }
    }
    return output;
}
}
