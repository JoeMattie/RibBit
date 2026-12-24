#pragma once

#include "core/model/Song.h"
#include "core/support/JobControl.h"
#include "core/support/Result.h"
#include "synth/mix/StereoBlock.h"

#include <cstdint>
#include <functional>
#include <optional>

namespace iconsequence {

/// Positions in the playing order, counted from 0. Both are included.
struct PositionRange {
    int first = 0;
    int last = 0;
};

struct RenderOptions {
    double sampleRate = 44100;
    /// After the last step, sounds may ring on until they have ended, but no longer than this. 0 cuts
    /// them off at the end of the last step.
    double longestTailSeconds = 10;
    /// Which part of the song to play. Empty for all of it.
    std::optional<PositionRange> positions = {};
};

/// Receives the sound piece by piece. An Error stops the render and is passed on.
using SoundReceiver = std::function<Status(StereoBlock)>;

/// Plays the song once, in order, faster than real time. This is exactly the sound of playback, but
/// without its delay. For a file, use RenderedSong, which also takes care of the ending and of the loudness.
Status renderSong(
    const Song& song, const RenderOptions& options, const SoundReceiver& receive, const JobControl& job = {});

/// The length of the song without its tail. 0 when nothing can play.
std::int64_t songFrames(const Song& song, double sampleRate, std::optional<PositionRange> positions = {});

} // namespace iconsequence
