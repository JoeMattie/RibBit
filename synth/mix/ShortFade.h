#pragma once

#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"

#include <cmath>
#include <cstddef>

namespace iconsequence {

/// How long an end takes that is faded, or it would click: 5 ms, as for a note that is cut off.
inline int shortFadeFrames(double sampleRate)
{
    return static_cast<int>(std::ceil(0.005 * sampleRate));
}

/// From the full level down to nothing, over the whole block.
inline void fadeOut(StereoBlock sound)
{
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame) {
        const float share = 1 - static_cast<float>(frame + 1) / static_cast<float>(sound.frames());
        sound.left[frame] *= share;
        sound.right[frame] *= share;
    }
}

inline void turnDown(StereoBlock sound, SmoothGain& gain)
{
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame) {
        const float now = gain.next();
        sound.left[frame] *= now;
        sound.right[frame] *= now;
    }
}

inline void add(StereoBlock out, StereoBlock sound, float gain = 1)
{
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame) {
        out.left[frame] += gain * sound.left[frame];
        out.right[frame] += gain * sound.right[frame];
    }
}

} // namespace iconsequence
