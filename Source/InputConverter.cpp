#include "InputConverter.h"

#include <algorithm>
#include <cmath>

namespace sampler
{
bool InputConverter::prepare(double inputRate) noexcept
{
    rate = 0.0;
    reset();
    // Restrict the input range so the fixed-size filter maintains a useful
    // transition band at the highest supported device rates.
    if (!std::isfinite(inputRate) || inputRate < 8000.0 || inputRate > 192000.0)
        return false;

    rate = inputRate;
    constexpr double pi = 3.14159265358979323846;
    const auto radius = std::max(32.0, std::ceil(32.0 * rate / 48000.0));
    activeTaps = 2 * static_cast<std::size_t>(radius) + 2;
    const auto cutoff = 0.42 * std::min(1.0, sampleRate / rate);
    for (std::size_t index = 0; index <= phaseCount; ++index)
    {
        const auto fraction = static_cast<double>(index) / phaseCount;
        auto& kernel = kernels[index];
        double sum = 0.0;
        for (std::size_t tap = 0; tap < activeTaps; ++tap)
        {
            const auto offset = static_cast<double>(tap) - radius - fraction;
            if (std::abs(offset) >= radius)
            {
                kernel[tap] = 0.0f;
                continue;
            }
            const auto angle = 2.0 * pi * cutoff * offset;
            const auto sinc = angle == 0.0 ? 1.0 : std::sin(angle) / angle;
            const auto window = 0.42 + 0.5 * std::cos(pi * offset / radius)
                                     + 0.08 * std::cos(2.0 * pi * offset / radius);
            kernel[tap] = static_cast<float>(2.0 * cutoff * sinc * window);
            sum += kernel[tap];
        }
        for (std::size_t tap = 0; tap < activeTaps; ++tap)
            kernel[tap] = static_cast<float>(kernel[tap] / sum);
    }
    return true;
}

void InputConverter::reset() noexcept
{
    phase = 0.0;
    head = 0;
    primed = false;
}

float InputConverter::sanitize(float sample) noexcept
{
    return std::isfinite(sample) ? std::clamp(sample, -4.0f, 4.0f) : 0.0f;
}
}
