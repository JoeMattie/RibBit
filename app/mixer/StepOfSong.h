#pragma once

#include "app.h"
#include "core/playback/Timing.h"

namespace iconsequence::mixer {

// How long a step of the song in view is now, in seconds.
inline double secondsOfStep(const AppContext& context)
{
    constexpr double inSeconds = 1; // Instead of the frames of a sample rate.
    return framesPerStep(context.editor.song().tempo, inSeconds) * (context.workspace.isAtHalfSpeed() ? 2 : 1);
}

} // namespace iconsequence::mixer
