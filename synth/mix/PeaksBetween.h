#pragma once

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// How high one side of a sound gets between two samples. A loudspeaker and an MP3 go there too, and with high tones
/// that can be far above each sample. It looks at three places on the way from one sample to the next. Counts samples
/// and never blocks.
class PeaksBetween {
public:
    static constexpr std::size_t mostAtOnce = 64;

    /// The peak that comes with a sample lies between the one so many frames before it and the one after that.
    static constexpr int lateBy = 8;

    PeaksBetween();

    /// Raises each level to the peak that comes with the sample, if that is higher. No more than mostAtOnce.
    void raise(std::span<float> levels, std::span<const float> sound);

    /// All that it remembers is this much quieter from now on.
    void turnDown(float gain);

private:
    static constexpr std::size_t reach = 2 * lateBy; ///< So many samples have a say in what lies in their middle.

    using Weights = std::array<float, reach>;
    std::array<Weights, 3> places;
    std::array<float, reach - 1 + mostAtOnce> samples{}; ///< The last ones from before, and then the new ones.
};

} // namespace iconsequence
