#pragma once

#include "SamplerEngine.h"

namespace sampler
{
// Causal, polyphase windowed-sinc converter. Prepare once per device rate.
// The filter delay is local to the take.
class InputConverter
{
public:
    bool prepare(double inputRate) noexcept;
    void reset() noexcept;

    template <typename Emit>
    void push(Frame input, Emit emit) noexcept
    {
        if (rate == 0.0)
            return;

        input = {sanitize(input.left), sanitize(input.right)};
        if (!primed)
        {
            history.fill(input);
            primed = true;
        }

        history[head] = input;
        phase += sampleRate;
        while (phase >= rate)
        {
            phase -= rate;
            const auto subphase = phase / sampleRate * phaseCount;
            const auto index = static_cast<std::size_t>(subphase);
            const auto lower = index < phaseCount ? index : phaseCount - 1;
            const auto blend = static_cast<float>(subphase - lower);
            Frame filtered{};
            for (std::size_t tap = 0; tap < activeTaps; ++tap)
            {
                const auto coefficient = kernels[lower][tap]
                    + blend * (kernels[lower + 1][tap] - kernels[lower][tap]);
                const auto frame = history[(head + historySize - tap) % historySize];
                filtered.left += frame.left * coefficient;
                filtered.right += frame.right * coefficient;
            }
            emit(filtered);
        }
        head = (head + 1) % historySize;
    }

private:
    static float sanitize(float sample) noexcept;
    static constexpr std::size_t tapCount = 258;
    static constexpr std::size_t historySize = 512;
    static constexpr std::size_t phaseCount = 128;

    std::array<std::array<float, tapCount>, phaseCount + 1> kernels{};
    std::array<Frame, historySize> history{};
    std::size_t head{}, activeTaps{};
    double rate{}, phase{};
    bool primed{};
};
}
