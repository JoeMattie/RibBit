#pragma once

#include "synth/mix/WatchedPieces.h"

namespace iconsequence {

/// What all tracks together sent to a delay or a reverb in a short piece of time.
struct SentPiece {
    float left = 0;        ///< The loudest sample that went in. 1 is 0 dB on a track.
    float right = 0;
    float stepSeconds = 0; ///< How long a step was, with half speed, also while the song is stopped.

    friend bool operator==(const SentPiece&, const SentPiece&) = default;
};

extern template class WatchedPieces<SentPiece>;
using WatchedSends = WatchedPieces<SentPiece>;

} // namespace iconsequence
