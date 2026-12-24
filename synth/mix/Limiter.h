#pragma once

#include "synth/mix/StereoBlock.h"

namespace iconsequence {

/// Keeps the mix below full scale. It turns the level down at once when a peak would go over, and up
/// again slowly afterwards. Sound that stays below the ceiling passes through unchanged, and nothing
/// is ever delayed.
class Limiter {
public:
    static constexpr float ceiling = 0.97f;

    explicit Limiter(double sampleRate);

    void process(StereoBlock block);

private:
    int holdFrames;
    int holdLeft = 0;
    float recovery;
    float peak = ceiling; ///< The peak it makes room for. At the ceiling, the sound passes unchanged.
};

} // namespace iconsequence
