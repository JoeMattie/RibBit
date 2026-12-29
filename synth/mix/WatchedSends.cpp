#include "synth/mix/WatchedSends.h"

#include <cmath>
#include <cstddef>

namespace iconsequence {

void showWhatGoesIn(WatchedSends& watched, StereoBlock in, float zeroDecibels, double stepSeconds)
{
    for (std::size_t frame = 0; frame < in.left.size(); ++frame)
        watched.add({.left = std::abs(in.left[frame]) / zeroDecibels,
            .right = std::abs(in.right[frame]) / zeroDecibels,
            .stepSeconds = static_cast<float>(stepSeconds)});
}

} // namespace iconsequence
