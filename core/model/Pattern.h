#pragma once

#include "core/model/Automation.h"
#include "core/model/Identity.h"
#include "core/model/Values.h"
#include "core/support/MapCount.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <variant>

namespace iconsequence {

// The shape of a song. The file holds these three numbers, and the app opens only songs that have the same.
inline constexpr int rowCount = 4;        ///< How many patterns can play together.
inline constexpr int tracksInPattern = 4; ///< The row of a pattern decides which tracks of the song these are.
inline constexpr int stepCount = 32;

inline constexpr int trackCount = rowCount * tracksInPattern;
inline constexpr int stepsPerBeat = 4;

/// What an arp note plays in turn, in semitones from its own pitch and in this order. One that is off is left out.
///
/// The first is the root. In a song it is the note itself, so it is 0. Only while keys are held can it be another one,
/// because the lowest key is the root and the note may have begun with a higher one.
class ArpPitches {
public:
    static constexpr std::size_t count = 5;
    /// So every chord of keys fits, however far they are apart.
    static constexpr int furthest = Pitch::highest - Pitch::lowest;

    /// Nothing for one that is off.
    std::optional<int> at(std::size_t place) const
    {
        const int semitones = stored.at(place);
        return semitones == off ? std::nullopt : std::optional(semitones);
    }

    /// One that is too far away is moved to the nearest that is allowed.
    void set(std::size_t place, std::optional<int> semitones)
    {
        stored.at(place) = static_cast<std::int8_t>(semitones ? std::clamp(*semitones, -furthest, furthest) : off);
    }

    friend bool operator==(const ArpPitches&, const ArpPitches&) = default;

private:
    static constexpr std::int8_t off = -128; // A song has many notes, so this takes one byte for each pitch.
    std::array<std::int8_t, count> stored{0, off, off, off, off};
};

/// Delay in twenty-fourths of the time between this step and the next, including shuffle.
class NoteOffset {
public:
    static constexpr std::array<int, 10> choices{0, 3, 6, 8, 9, 12, 15, 16, 18, 21};

    constexpr NoteOffset() = default;
    explicit constexpr NoteOffset(int parts)
    {
        if (std::find(choices.begin(), choices.end(), parts) != choices.end())
            value = static_cast<std::uint8_t>(parts);
    }

    constexpr int parts() const { return value; }
    constexpr double fraction() const { return value / 24.0; }

    friend bool operator==(const NoteOffset&, const NoteOffset&) = default;

private:
    std::uint8_t value = 0;
};

struct Note {
    Pitch pitch{60};
    InstrumentNumber instrument{1};
    Velocity velocity{127};
    bool glide = false;
    /// Only an arp note has these. It plays them whatever the arpeggiator of its instrument is set to, and takes only the
    /// speed from there.
    std::optional<ArpPitches> arp{};
    NoteOffset offset{};

    friend bool operator==(const Note&, const Note&) = default;
};

struct Empty {
    friend bool operator==(const Empty&, const Empty&) = default;
};

/// Lets go of the note playing on this track.
struct Stop {
    friend bool operator==(const Stop&, const Stop&) = default;
};

/// Ends the pattern before this step, on every track. Patterns that play together all end with it.
struct PatternBreak {
    friend bool operator==(const PatternBreak&, const PatternBreak&) = default;
};

using Slot = std::variant<Empty, Note, Stop, PatternBreak>;

using TrackSlots = std::array<Slot, stepCount>;

/// One slot of the grid. Both count from 0, so the slot at the top left is {0, 0}.
/// In a Pattern, the track counts in the pattern. Everywhere else it counts through all rows.
struct SlotPosition {
    int track = 0;
    int step = 0;

    friend bool operator==(const SlotPosition&, const SlotPosition&) = default;
};

constexpr bool isInGrid(SlotPosition position)
{
    return position.track >= 0 && position.track < trackCount && position.step >= 0 && position.step < stepCount;
}

constexpr int rowOf(int track)
{
    return track / tracksInPattern;
}

/// Where a slot of the whole grid lies in the pattern of its row.
constexpr SlotPosition inPattern(SlotPosition position)
{
    return {position.track % tracksInPattern, position.step};
}

/// The back of a pattern: at most one automation note behind each slot, in the order in which they play. Notes on the same
/// step play from the top track down, so when two change the same control, the lower one counts.
struct AsPlayed {
    bool operator()(SlotPosition one, SlotPosition other) const
    {
        return std::tie(one.step, one.track) < std::tie(other.step, other.track);
    }
};
using Automation = std::map<SlotPosition, AutomationNote, AsPlayed>;

/// The notes of a few tracks. It can stand in any row, and in many places of the song.
struct Pattern {
    PatternId id{};
    /// Tells the pattern from another one that gets the same id later. A pattern that is edited keeps it.
    Identity identity{};
    /// Whether it began empty in a slot that had no pattern: with NEW, or for the first note or break there. Undo of
    /// that takes it away again. It is not saved, and a copy starts without it.
    bool beganEmpty = false;
    std::array<TrackSlots, tracksInPattern> slots{};
    /// Its tracks count in the pattern. An automation note changes the controls that it names, wherever the pattern stands.
    Automation automation{};
    /// The app keeps it, but does not show it yet.
    std::optional<OwnColour> colour{};
    MapCount mapCount{};

    /// Throws std::out_of_range when the position is outside the pattern.
    Slot& at(SlotPosition position)
    {
        return slots.at(static_cast<std::size_t>(position.track)).at(static_cast<std::size_t>(position.step));
    }
    const Slot& at(SlotPosition position) const
    {
        return slots.at(static_cast<std::size_t>(position.track)).at(static_cast<std::size_t>(position.step));
    }

    /// Compares what is saved, so neither the identity nor how the pattern came about.
    friend bool operator==(const Pattern& one, const Pattern& other)
    {
        return one.id == other.id && one.slots == other.slots && one.automation == other.automation
            && one.colour == other.colour;
    }
};

/// Whether nothing stands on the front or on the back.
bool isEmpty(const Pattern& pattern);

/// How many steps play before the first pattern break, from 0 to 32.
int playedStepCount(const Pattern& pattern);

} // namespace iconsequence
