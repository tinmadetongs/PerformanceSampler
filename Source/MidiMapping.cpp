#include "MidiMapping.h"

#include <algorithm>
#include <cmath>

namespace sampler::midi
{
namespace
{
Event command(CommandKind kind, float value = 0.0f) noexcept
{
    return {Action::command, {kind, value}};
}
}

std::optional<Event> decode(int status, int number, int value, bool launchpad) noexcept
{
    if (status < 0 || status > 255 || number < 0 || number > 127 || value < 0 || value > 127)
        return {};

    const auto type = status & 0xf0;
    if ((status & 0x0f) == tapeChannel - 1 || (launchpad && (status & 0x0f) != 0))
        return {};
    const auto level = static_cast<float>(value) / 127.0f;
    if (type == 0xb0 && number == 20)
        return command(CommandKind::speed, 0.5f + 0.5f * level);
    if (type == 0xb0 && number == 21)
        return command(CommandKind::volume, level);

    if (value == 0 || (type != 0x90 && type != 0xb0))
        return {};
    if (type == 0xb0 && (!launchpad || ((number < 91 || number > 96) && number != confirmButton && number != cancelButton)))
        return {};
    if (launchpad && type == 0x90)
    {
        const auto row = number / 10;
        const auto column = number % 10;
        if (row >= 1 && row <= 8)
        {
            const auto fraction = static_cast<float>(row - 1) / 7.0f;
            if (column == 1)
                return command(CommandKind::speed, 0.5f + 0.5f * fraction);
            if (column == 8)
                return command(CommandKind::volume, fraction);
        }
    }

    if (number == transportPad)
        return command(CommandKind::transport);
    if (number == writeButton || number == playButton)
        return command(CommandKind::mode, static_cast<float>(number == writeButton ? Mode::write : Mode::play));
    if (number >= pad(7, 3) && number <= pad(7, 6))
        return command(CommandKind::bank, static_cast<float>(number - pad(7, 3)));
    if (number >= pad(4, 3) && number <= pad(4, 5))
        return command(CommandKind::trigger, static_cast<float>(number - pad(4, 3)));
    for (std::size_t index = 0; index < memoryButtons.size(); ++index)
        if (number == memoryButtons[index])
            return Event{Action::requestMemory, {CommandKind::memory, static_cast<float>(memorySeconds[index])}};
    if (number == (launchpad ? confirmButton : 97))
        return Event{Action::confirm};
    if (number == (launchpad ? cancelButton : 98))
        return Event{Action::cancel};
    return {};
}

bool Colour::operator==(const Colour& other) const noexcept
{
    return red == other.red && green == other.green && blue == other.blue;
}

Lights lightsFor(const AudioStatus& state, bool confirming, bool error, State recentStop) noexcept
{
    Lights result{};
    constexpr Colour red{105, 4, 2}, green{3, 94, 22}, amber{112, 48, 1},
                     blue{1, 37, 105}, purple{73, 8, 92}, white{62, 62, 62};
    constexpr Colour dimRed{16, 0, 0}, dimGreen{0, 13, 2},
                     dimAmber{15, 6, 0}, dimPurple{12, 1, 16}, dimWhite{7, 7, 7};
    result[writeButton] = state.mode == Mode::write ? red : dimRed;
    result[playButton] = state.mode == Mode::play ? green : dimGreen;
    result[confirmButton] = confirming ? amber : Colour{};
    result[cancelButton] = confirming ? red : Colour{};
    const bool recording = state.transport == State::recording;
    const bool playing = state.transport == State::playing;
    const auto activity = recording ? red : green;
    result[transportPad] = error ? amber : !state.running ? dimWhite
        : recording || playing ? activity : recentStop == State::recording ? dimRed
        : recentStop == State::playing ? dimGreen : white;

    for (std::size_t bank = 0; bank < bankCount; ++bank)
    {
        const auto bit = 1U << bank;
        const auto selected = (state.selection & bit) != 0;
        const auto occupied = (state.occupied & bit) != 0;
        const auto column = 3 + static_cast<int>(bank);
        result[pad(7, column)] = selected ? amber : dimAmber;
        result[pad(5, column)] = (recording && selected) || (playing && bank == state.playingBank)
            ? activity : occupied ? white : dimWhite;
    }
    for (std::size_t index = 0; index < memoryButtons.size(); ++index)
    {
        result[memoryButtons[index]] = static_cast<int>(state.memory) == memorySeconds[index] ? amber : dimAmber;
        result[pad(4, 3 + static_cast<int>(index))] = static_cast<std::size_t>(state.trigger) == index
            ? purple : dimPurple;
    }

    const auto speedRow = 1 + static_cast<int>(std::round((state.speed - 0.5f) * 14.0f));
    const auto volumeRow = 1 + static_cast<int>(std::round(state.volume * 7.0f));
    for (int row = 1; row <= 8; ++row)
    {
        result[pad(row, 1)] = row <= speedRow ? blue : dimWhite;
        result[pad(row, 8)] = row <= volumeRow && state.volume > 0.0f ? green : dimWhite;
    }
    if (recording || playing)
    {
        const auto filled = static_cast<int>(std::ceil(state.progress * 6.0));
        for (int index = 0; index < 6; ++index)
            result[pad(3, index + 2)] = index < filled ? activity : dimWhite;
    }

    return result;
}

Packet lightsPacket(const Lights& lights, const Lights* previous) noexcept
{
    Packet packet{};
    for (const auto byte : launchpadHeader)
        packet.data[packet.size++] = byte;
    packet.data[packet.size++] = 0x03;
    for (std::size_t index = 11; index < lights.size(); ++index)
    {
        if (index % 10 == 0 || (previous != nullptr && lights[index] == (*previous)[index]))
            continue;
        const auto colour = lights[index];
        for (const auto byte : {std::uint8_t{3}, static_cast<std::uint8_t>(index),
                                colour.red, colour.green, colour.blue})
            packet.data[packet.size++] = byte;
    }
    return packet;
}
}
