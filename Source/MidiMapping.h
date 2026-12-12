#pragma once

#include "AudioSession.h"

#include <optional>

namespace sampler::midi
{
constexpr int pad(int row, int column) noexcept { return row * 10 + column; }
inline constexpr int writeButton = 91, playButton = 92, confirmButton = 89, cancelButton = 79;
inline constexpr int samplerPageButton = 97, tapePageButton = 98, tapeChannel = 16;
inline constexpr int transportPad = pad(1, 5);
inline constexpr std::array<int, 3> memoryButtons{94, 95, 96};
inline constexpr std::array<int, 3> memorySeconds{4, 8, 12};
inline constexpr std::array<std::uint8_t, 5> launchpadHeader{0, 0x20, 0x29, 0x02, 0x0c};

enum class Action { command, requestMemory, confirm, cancel };
struct Event
{
    Action action{Action::command};
    Command command{};
};

std::optional<Event> decode(int status, int number, int value, bool launchpad) noexcept;

struct Colour
{
    std::uint8_t red{}, green{}, blue{};
    bool operator==(const Colour& other) const noexcept;
};
using Lights = std::array<Colour, 100>;
Lights lightsFor(const AudioStatus& state, bool confirming, bool error, State recentStop) noexcept;

struct Packet
{
    std::array<std::uint8_t, 506> data{};
    std::size_t size{};
};
Packet lightsPacket(const Lights& lights, const Lights* previous) noexcept;
}
