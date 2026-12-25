#pragma once

#include "core/model/Identity.h"
#include "core/model/Values.h"

#include <array>
#include <cstddef>
#include <variant>

namespace iconsequence {

// The shape of a song.
inline constexpr int rowCount = 4;        ///< How many patterns can play together.
inline constexpr int tracksInPattern = 3; ///< The row of a pattern decides which tracks of the song these are.
inline constexpr int stepCount = 32;

inline constexpr int trackCount = rowCount * tracksInPattern;
inline constexpr int stepsPerBeat = 4;

struct Note {
    Pitch pitch{60};
    InstrumentNumber instrument{1};
    Velocity velocity{127};
    bool glide = false;

    friend bool operator==(const Note&, const Note&) = default;
};

struct Empty {
    friend bool operator==(const Empty&, const Empty&) = default;
};

/// Lets go of the note playing on this track.
struct Stop {
    friend bool operator==(const Stop&, const Stop&) = default;
};

/// Ends the pattern before this step, on every track.
struct PatternBreak {
    friend bool operator==(const PatternBreak&, const PatternBreak&) = default;
};

using Slot = std::variant<Empty, Note, Stop, PatternBreak>;

/// One slot of the grid. Both count from 0, so the slot at the top left is {0, 0}.
struct SlotPosition {
    int track = 0;
    int step = 0;

    friend bool operator==(const SlotPosition&, const SlotPosition&) = default;
};

constexpr bool isInGrid(SlotPosition position)
{
    return position.track >= 0 && position.track < trackCount && position.step >= 0 && position.step < stepCount;
}

struct Pattern {
    PatternId id{};
    /// Tells the pattern from another one that gets the same id later. A pattern that is edited keeps it.
    Identity identity{};
    std::array<std::array<Slot, stepCount>, trackCount> slots{};

    /// Throws std::out_of_range when the position is outside the grid.
    Slot& at(SlotPosition position)
    {
        return slots.at(static_cast<std::size_t>(position.track)).at(static_cast<std::size_t>(position.step));
    }
    const Slot& at(SlotPosition position) const
    {
        return slots.at(static_cast<std::size_t>(position.track)).at(static_cast<std::size_t>(position.step));
    }

    /// Compares what is saved, so not the identity.
    friend bool operator==(const Pattern& one, const Pattern& other)
    {
        return one.id == other.id && one.slots == other.slots;
    }
};

/// How many steps play before the first pattern break, from 0 to 32.
int playedStepCount(const Pattern& pattern);

} // namespace iconsequence
