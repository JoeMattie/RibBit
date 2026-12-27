#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"

#include <span>
#include <vector>

namespace iconsequence {

enum class TailEnd { faded, nextNote, stop, endOfPattern };

/// How long a note rings in the grid, and how loud it is on the way.
///
/// Places count in steps from the left edge of the grid, as the playhead crosses them: 2.5 is the middle of the third
/// slot, also when the shuffle makes that step longer or shorter.
struct Tail {
    int step = 0;   ///< Where its note stands.
    double end = 0; ///< Where the sound is 60 dB down, or where something cuts it off before.
    TailEnd endedBy = TailEnd::faded;

    /// Between these places it has at least a tenth of its full loudness. With a slow Attack that begins after the
    /// note, and it may never happen. Then both are the same.
    double loudFrom = 0;
    double loudTo = 0;

    /// One for each tick from the note to the end, as NoteLoudness counts it.
    std::vector<float> loudness;
    Shuffle shuffle{0}; ///< Says where these ticks are.

    /// 0 outside the tail.
    float loudnessAt(double place) const;

    /// Whether the note colours this slot on the chip of its pattern: its own always, and another one when the note
    /// has a tenth of its full loudness in the middle of it.
    bool fills(int slot) const;
};

/// The tails of all notes on a track, one for each, from left to right. That of a note without an instrument is empty.
///
/// The pattern ends after `playedSteps`. The notes after that have tails as well, but none crosses it.
/// `instruments` is indexed from instrument number 1.
std::vector<Tail> tailsOf(const TrackSlots& track, int playedSteps, std::span<const InstrumentSound> instruments,
    Tempo tempo, Shuffle shuffle);

} // namespace iconsequence
