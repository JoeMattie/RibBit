#include "synth/mix/Limiter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace iconsequence {

namespace {

// Longer than half a cycle of the lowest note, so that the level does not follow the wave itself.
constexpr double holdSeconds = 0.025;
constexpr double recoverySeconds = 0.2;

} // namespace

Limiter::Limiter(double sampleRate)
    : holdFrames(static_cast<int>(holdSeconds * sampleRate))
    , recovery(static_cast<float>(std::exp(-1 / (recoverySeconds * sampleRate))))
{
}

void Limiter::process(StereoBlock block)
{
    for (std::size_t frame = 0; frame < block.left.size(); ++frame) {
        float& left = block.left[frame];
        float& right = block.right[frame];
        const float loudest = std::max(std::abs(left), std::abs(right));
        if (loudest >= peak) {
            peak = loudest;
            holdLeft = holdFrames;
        } else if (holdLeft > 0) {
            --holdLeft;
        } else {
            peak = std::max(ceiling, peak * recovery);
        }
        left *= ceiling / peak;
        right *= ceiling / peak;
    }
}

} // namespace iconsequence
