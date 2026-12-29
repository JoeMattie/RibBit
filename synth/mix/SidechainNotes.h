#pragma once

#include "core/model/Pattern.h"
#include "core/playback/StepAhead.h"

#include <bitset>
#include <cstdint>
#include <span>

namespace iconsequence {

/// When the notes of each track begin, for the pumpers that listen to one. It is for one block, in which no note begins
/// after the first frame.
struct SidechainNotes {
    /// The tracks on which a note begins with the first frame, of the song or by hand, also when nobody hears it.
    std::bitset<trackCount> begin;
    /// The number of the step that plays. The steps in `ahead` count on from it. A new Play goes on far behind them.
    std::uint32_t step = 0;
    /// What comes next, for a duck that begins before its note. Empty while no pumper needs it.
    std::span<const StepAhead> ahead;

    /// So many are enough. No duck begins earlier than 8 steps or 1 second before its note.
    static constexpr std::size_t mostAhead = 20;
};

} // namespace iconsequence
