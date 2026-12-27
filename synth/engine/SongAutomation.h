#pragma once

#include "core/model/Song.h"
#include "synth/instruments/ControlTable.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace iconsequence {

/// The controls of a song that automation notes can change have numbers here, so that the sound thread needs no names.
/// First come the settings of all instruments that a song can have, then the tracks, then the master volume.
namespace automated {

enum class TrackControl { volume, mute, solo, count };

inline constexpr std::size_t controlsOfTrack = static_cast<std::size_t>(TrackControl::count);
inline constexpr std::size_t firstOfTracks = InstrumentNumber::highest * controlCount;
inline constexpr std::size_t masterVolume = firstOfTracks + trackCount * controlsOfTrack;
inline constexpr std::size_t count = masterVolume + 1;

} // namespace automated

/// One change of an automation note.
struct PreparedChange {
    std::uint16_t control;
    std::uint16_t perRow; ///< How much further on the control is with each row, for one that belongs to the row.
    float value;          ///< As in InstrumentSound. A volume goes from 0 to 100, and a switch is 0 or 1.

    std::size_t controlIn(int row) const { return control + static_cast<std::size_t>(row) * perRow; }
};

/// The automation of a song, worked out for the sound thread. It never changes, and empty it takes no memory.
class SongAutomation {
public:
    SongAutomation() = default;

    /// Allocates memory and builds waveforms, so call it away from the sound thread. `sounds` are the ones of the song.
    /// `playedBefore` is what a longer song has played before the first column of this one.
    SongAutomation(const Song& song, std::span<const InstrumentSound> sounds, std::span<const Column> playedBefore);

    bool isEmpty() const { return patterns.empty(); }

    /// What the pattern with this index in Song::patterns changes on a step, in the order in which it counts.
    std::span<const PreparedChange> changesOn(std::size_t pattern, int step) const;

    /// The controls that change anywhere, and beside them their values at the start of a column, when the song has played
    /// from its beginning up to there. One that is still as the song has it is not a number.
    std::span<const std::uint16_t> controls() const { return changed; }
    std::span<const float> valuesBefore(int place) const;

    /// Any sound with this wave at this width, or the nearest width that there is. Null when automation never leads to it.
    const InstrumentSound* soundWithWave(Waveform waveform, float width) const;

private:
    struct StepsOfPattern {
        std::array<std::uint32_t, stepCount + 1> first{}; ///< In changes. The last one is the end of step 32.
    };

    void addPattern(const Pattern& pattern);
    void addNote(const AutomationNote& note);
    void findControls(const Song& song, std::span<const Column> playedBefore);
    void workOutColumns(const Song& song, std::span<const Column> playedBefore);
    void prepareWaves(std::span<const InstrumentSound> sounds);

    template <typename Action>
    void forEachChange(const Song& song, const Column& column, int steps, Action action) const;

    std::vector<int> numberOfPattern; ///< By the index in the song. It counts in patterns, or is -1.
    std::vector<StepsOfPattern> patterns;
    std::vector<PreparedChange> changes;
    std::vector<std::uint16_t> changed;
    std::vector<float> values; ///< Of all columns, one after the other.
    std::vector<InstrumentSound> waves; ///< Sorted by wave, then by width.
};

} // namespace iconsequence
