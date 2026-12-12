#pragma once

#include "InputConverter.h"

#include <atomic>

namespace sampler
{
enum class CommandKind { bank, memory, confirmedMemory, mode, trigger, transport, speed, volume };
struct Command
{
    CommandKind kind;
    float value{};
};

enum class AudioIssue { none, stereoInputRequired, stereoOutputRequired, unsupportedRate };

struct AudioStatus
{
    unsigned selection{}, occupied{};
    Memory memory{};
    Mode mode{};
    Trigger trigger{};
    State transport{};
    AudioIssue issue{};
    bool running{};
    double progress{};
    std::size_t playingBank{bankCount};
    float speed{1.0f}, volume{1.0f};
};

struct AudioLevels
{
    Frame input, output;
};

// start(), stop(), and process() are serialized by the device adapter.
// The message thread is the sole submit() caller and reads published status.
class AudioSession
{
public:
    void start(double sampleRate) noexcept;
    void stop() noexcept;
    void process(const float* leftIn, const float* rightIn, float* leftOut, float* rightOut,
                 int frames) noexcept;
    bool submit(Command command) noexcept;
    AudioStatus status() const noexcept;
    AudioLevels levels() const noexcept;
    std::array<unsigned, bankCount> bankMilliseconds() const noexcept;

private:
    struct Entry { Command command{}; unsigned stream{}; };
    static constexpr unsigned queueSize = 64;
    void apply(Command command, bool stereoInput, bool stereoOutput) noexcept;
    void publish() noexcept;
    void startTransition() noexcept;
    Frame render() noexcept;
    void publishLevels(AudioLevels peaks, int frames) noexcept;

    static_assert(std::atomic<unsigned>::is_always_lock_free, "Audio state requires lock-free atomics");
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free, "Meters require lock-free atomics");
    std::array<Entry, queueSize> commands{};
    std::atomic<unsigned> readIndex{}, writeIndex{}, stream{};
    std::atomic<std::uint64_t> published{}, publishedLevels{}, publishedBankLengths{};
    AudioLevels heldLevels{};
    Frame lastOutput{}, transitionFrom{};
    int transitionLength{1}, transitionFrames{};
    float currentSpeed{1.0f}, targetSpeed{1.0f}, currentGain{1.0f}, targetGain{1.0f};
    float gainStep{1.0f}, volumePosition{1.0f};
    Engine engine;
    InputConverter converter;
    double deviceRate{};
    bool recordingRateSupported{}, running{};
    AudioIssue issue{AudioIssue::none};
};
}
