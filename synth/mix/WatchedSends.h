#pragma once

#include "synth/mix/StereoBlock.h"
#include "synth/mix/WatchedPieces.h"

namespace iconsequence {

/// What went into a delay or a reverb in a short piece of time: what all tracks sent there, or all of the sound of the
/// four tracks or of Master that it stands on.
struct SentPiece {
    float left = 0;        ///< The loudest sample that went in. 1 is 0 dB on the meters there.
    float right = 0;
    float stepSeconds = 0; ///< How long a step was, with half speed, also while the song is stopped.

    friend bool operator==(const SentPiece&, const SentPiece&) = default;
};

extern template class WatchedPieces<SentPiece>;
using WatchedSends = WatchedPieces<SentPiece>;

/// Adds all of `in`. `zeroDecibels` is the level that a person sees as 0 dB there. Sound thread.
void showWhatGoesIn(WatchedSends& watched, StereoBlock in, float zeroDecibels, double stepSeconds);

} // namespace iconsequence
