#pragma once

#include "synth/mix/Sidechains.h"
#include "synth/mix/TrackBuffers.h"

#include <array>
#include <cstddef>
#include <vector>

namespace iconsequence {

/// Hears how loud the tracks are that something listens to, and remembers the last of it for a sound that is late. Safe
/// on the sound thread, apart from the constructor.
class RecentLevels {
public:
    using Wanted = std::array<bool, trackCount>;

    /// No block may be longer than `mostFrames`, and no sound later than `mostFramesLate`.
    RecentLevels(int mostFrames, int mostFramesLate);

    /// Once for each block. A track that is new here has been silent so far.
    SidechainLevels listenTo(const TrackBlocks& tracks, const Wanted& wanted);

    /// All tracks have been silent so far.
    void forget() { isKnown.fill(false); }

private:
    std::size_t framesKept;
    std::size_t framesOfTrack;
    std::size_t framesOfLastBlock = 0;
    std::vector<float> levels; ///< For each track first what it remembers, and then room for a block.
    Wanted isKnown{};
};

} // namespace iconsequence
