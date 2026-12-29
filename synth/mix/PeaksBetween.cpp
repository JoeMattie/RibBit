#include "synth/mix/PeaksBetween.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

/// A sound that has nothing above half of the sample rate is the sum of its samples, each one spread out as sin(x) / x.
/// A window takes that to 0 where the samples end that have a say.
PeaksBetween::PeaksBetween()
{
    for (std::size_t place = 0; place < places.size(); ++place)
        for (std::size_t sample = 0; sample < reach; ++sample) {
            const double way = static_cast<double>(place + 1) / static_cast<double>(places.size() + 1);
            const double distance = std::numbers::pi * (static_cast<double>(sample) - (lateBy - 1) - way);
            const double window = std::cos(distance / reach);
            places[place][sample] = static_cast<float>(window * window * std::sin(distance) / distance);
        }
}

void PeaksBetween::raise(std::span<float> levels, std::span<const float> sound)
{
    std::ranges::copy(sound, samples.begin() + reach - 1);
    for (const Weights& weights : places) {
        std::array<float, mostAtOnce> heights{};
        for (std::size_t sample = 0; sample < reach; ++sample)
            for (std::size_t frame = 0; frame < sound.size(); ++frame)
                heights[frame] += weights[sample] * samples[frame + sample];
        for (std::size_t frame = 0; frame < sound.size(); ++frame)
            levels[frame] = std::max(levels[frame], std::abs(heights[frame]));
    }
    std::copy_n(samples.begin() + static_cast<std::ptrdiff_t>(sound.size()), reach - 1, samples.begin());
}

void PeaksBetween::turnDown(float gain)
{
    for (float& sample : samples)
        sample *= gain;
}

} // namespace iconsequence
