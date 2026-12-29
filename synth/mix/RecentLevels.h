#pragma once

#include "synth/mix/Sidechains.h"
#include "synth/mix/TrackBuffers.h"

#include <array>
#include <cstddef>
#include <vector>

namespace iconsequence {

/// Keeps the stereo sound of the tracks that something listens to, and remembers the last of it for a sound that is
/// late. Safe on the sound thread, apart from the constructor.
class RecentLevels {
public:
    using Wanted = std::array<bool, trackCount>;

    /// No block may be longer than `mostFrames`, and no sound later than `mostFramesLate`.
    RecentLevels(int mostFrames, int mostFramesLate);

    /// Once for each block. A track that is new here has been silent so far.
    SidechainSounds listenTo(const TrackBlocks& tracks, const Wanted& wanted);

    /// All tracks have been silent so far.
    void forget() { isKnown.fill(false); }

private:
    std::size_t framesKept;
    std::size_t framesOfTrack;
    std::size_t framesOfLastBlock = 0;
    std::vector<float> samples; ///< For each track, left then right: first what it remembers, then room for a block.
    Wanted isKnown{};
};

} // namespace iconsequence
