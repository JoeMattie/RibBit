#pragma once

#include "core/model/Pattern.h"
#include "core/playback/StepAhead.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <span>

namespace iconsequence {

/// When the notes of each track begin, for the pumpers that listen to one and for distortion pedals in Shoot mode. It
/// is for one block.
struct SidechainNotes {
    /// Notes of the song or played by hand, also when nobody hears them.
    std::bitset<trackCount> begin;
    std::array<int, trackCount> frame{};
    /// Velocity (1 to 127) of a non-glide note starting on the first frame of each track, or 0 when none starts.
    std::array<std::uint8_t, trackCount> velocity{};
    bool onBus = false; ///< Every velocity launches on the same mixed signal.
    /// MIDI pitch (Pitch::lowest..Pitch::highest) of a note starting (including glide) on the first frame of each
    /// track, or 0 when none starts.
    std::array<std::uint8_t, trackCount> pitch{};
    /// Audible velocity (1 to 127) paired with `pitch` for deterministic bus tie-breaking, or 0 when none starts.
    std::array<std::uint8_t, trackCount> pitchVelocity{};
    /// The number of the step that plays. The steps in `ahead` count on from it. A new Play goes on far behind them.
    std::uint32_t step = 0;
    /// What comes next, for a duck that begins before its note. Empty while no pumper needs it.
    std::span<const StepAhead> ahead;

    /// So many are enough. No duck begins earlier than 8 steps or 1 second before its note.
    static constexpr std::size_t mostAhead = 20;
};

} // namespace iconsequence
