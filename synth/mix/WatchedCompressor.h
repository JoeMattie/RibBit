#pragma once

#include "synth/mix/WatchedPieces.h"

namespace iconsequence {

/// What a compressor did with a short piece of sound.
struct CompressedPiece {
    float before = 0;   ///< How loud all together was, as the compressor measures it. 1 is 0 dB on a track.
    float squashed = 0; ///< The most that it took away, in decibels. Its Gain does not count.
    float after = 0;    ///< The loudest sample that came out, also with its Gain.

    friend bool operator==(const CompressedPiece&, const CompressedPiece&) = default;
};

extern template class WatchedPieces<CompressedPiece>;
using WatchedCompressor = WatchedPieces<CompressedPiece>;

} // namespace iconsequence
