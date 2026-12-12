#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace sampler
{
inline constexpr int sampleRate = 33000;
inline constexpr std::size_t bankCount = 4;
enum class Memory { seconds4 = 4, seconds8 = 8, seconds12 = 12 };
enum class Mode { write, play };
enum class Trigger { repeatTrigger, trigger, repeat };
enum class State { idle, recording, playing };

struct PcmFrame { std::int16_t left{}, right{}; };
struct Frame { float left{}, right{}; };

struct Bank
{
    std::size_t length{};
    std::uint64_t take{};
    std::size_t takeOffset{};
    double referenceSpeed{1.0};
};

// Single owner. Construct before processing. The input to recordFrame must already
// be converted to sampleRate. No device or UI calls are made by this class.
class Engine
{
public:
    Engine();
    static std::int16_t quantize(float sample) noexcept;
    static constexpr std::size_t capacityPerBank(Memory value) noexcept
    {
        return static_cast<std::size_t>(value) * sampleRate / bankCount;
    }

    void toggleBank(std::size_t index) noexcept;
    bool isSelected(std::size_t index) const noexcept;
    std::size_t selectedCapacity() const noexcept;
    const std::array<Bank, bankCount>& banks() const noexcept { return information; }
    Memory memory() const noexcept { return memoryMode; }
    State state() const noexcept { return transportState; }
    Mode currentMode() const noexcept { return mode; }
    Trigger currentTrigger() const noexcept { return trigger; }
    double progress() const noexcept;
    std::size_t playingBank() const noexcept;
    void halt() noexcept;

    bool setMemory(Memory value, bool confirmed = false) noexcept;
    void setMode(Mode value) noexcept;
    void setTrigger(Trigger value) noexcept;
    void setSpeed(double value) noexcept;
    void setVolume(float value) noexcept;
    void pressTransport() noexcept;
    void recordFrame(Frame input) noexcept;
    Frame nextFrame(double deviceRate) noexcept;

private:
    static constexpr std::size_t maxTakeFrames = static_cast<int>(Memory::seconds12) * sampleRate;
    static constexpr std::size_t takeSlots = bankCount + 1;
    void captureSelection() noexcept;
    void finalize() noexcept;
    void stop() noexcept;
    PcmFrame read(std::size_t bank, std::size_t offset) const noexcept;
    bool isContiguous(std::size_t first, std::size_t second) const noexcept;

    std::vector<PcmFrame> stored;
    std::array<std::size_t, bankCount> bankSlots{};
    std::size_t writeSlot{};
    std::array<Bank, bankCount> information{};
    std::array<bool, bankCount> selected{};
    std::array<std::size_t, bankCount> active{};
    std::size_t activeCount{}, writeLength{}, writeCapacity{}, playBank{};
    std::uint64_t takeCounter{};
    double position{}, positionError{}, speed{1.0}, referenceSpeed{1.0};
    float volume{1.0f};
    Memory memoryMode{Memory::seconds4};
    Mode mode{Mode::play};
    Trigger trigger{Trigger::trigger};
    State transportState{State::idle};
};
}
