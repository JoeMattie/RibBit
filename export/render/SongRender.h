#pragma once

#include "core/model/Song.h"
#include "core/support/JobControl.h"
#include "core/support/Result.h"
#include "synth/mix/StereoBlock.h"

#include <functional>

namespace iconsequence {

struct RenderOptions {
    double sampleRate = 44100;
    /// After the last step, sounds may ring on until they are silent, but no longer than this. 0 cuts
    /// them off at the end of the last step.
    double longestTailSeconds = 10;
};

/// Receives the sound piece by piece. An Error stops the render and is passed on.
using SoundReceiver = std::function<Status(StereoBlock)>;

/// Plays the song once, in order, faster than real time. WAV and MP3 export both use it.
Status renderSong(
    const Song& song, const RenderOptions& options, const SoundReceiver& receive, const JobControl& job = {});

} // namespace iconsequence
