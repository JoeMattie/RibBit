#pragma once

#include "synth/mix/StereoBlock.h"

#include <cstddef>
#include <span>
#include <vector>

namespace iconsequence {

/// Remembers the last moment of a sound that can stop at any time, because it would click if it just stopped. Nobody
/// knows how it would have gone on. But most sounds are waves that repeat, so it goes on here as it did after the
/// moment that was most like its last one, and somebody fades that. Safe on the sound thread, apart from the
/// constructor.
class RecentSound {
public:
    explicit RecentSound(double sampleRate);

    void take(StereoBlock sound);
    void clear();

    /// Fills `out` with how the sound could go on.
    void goOn(StereoBlock out) const;

    /// Whether there is nothing that could go on.
    bool isSilent() const { return soundingFrames == 0; }

private:
    struct Side {
        /// The oldest one first.
        std::span<const float> sinceLongAgo(std::size_t oldest) const;

        std::vector<float> twice; ///< The same frames two times in a row. So all of them are together from `next` on.
    };

    std::size_t framesOfWave() const;

    std::size_t framesKept;
    Side left;
    Side right;
    std::size_t next = 0;   ///< Where the next frame goes.
    int soundingFrames = 0; ///< So many more silent ones have to come until the last moment is silent.
};

} // namespace iconsequence
