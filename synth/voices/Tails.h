#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"

#include <array>
#include <bitset>
#include <optional>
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

    /// How loud it is at the start of each tick, from the note to the end. A new note begins at 0.
    std::vector<float> loudness;
    Shuffle shuffle{0}; ///< Says where these ticks are.

    /// 0 outside the tail.
    float loudnessAt(double place) const;

    /// Whether the note colours this slot on the chip of its pattern: its own always, and another one when the note
    /// has a tenth of its full loudness in the middle of it.
    bool fills(int slot) const;

    friend bool operator==(const Tail&, const Tail&) = default;
};

/// Every step with an END on any of these tracks. A track that ends together with this one is among them.
using EndSteps = std::bitset<stepCount>;

/// The steps with an END on any of these tracks. The track itself must be included for its own ENDs to count.
EndSteps endSteps(std::span<const TrackSlots> tracks);

/// The tails of all notes on a track, one for each, from left to right. That of a note without an instrument is empty.
///
/// No tail crosses a step in `ends`. Notes after an END have tails as well. `ends` includes the ENDs of this track.
/// `instruments` is indexed from instrument number 1.
std::vector<Tail> tailsOf(const TrackSlots& track, const EndSteps& ends, std::span<const InstrumentSound> instruments,
    Tempo tempo, Shuffle shuffle);

/// For each slot, the step of the note that colours it on the chip of its pattern, or nothing.
using FilledSlots = std::array<std::optional<int>, stepCount>;

/// What Tail::fills() says about all tails of a track, for those who need nothing else of them. It takes about a
/// hundredth of the time of tailsOf(), because it looks at one moment of each slot and not at every tick.
FilledSlots filledSlotsOn(const TrackSlots& track, const EndSteps& ends, std::span<const InstrumentSound> instruments,
    Tempo tempo, Shuffle shuffle);

} // namespace iconsequence
