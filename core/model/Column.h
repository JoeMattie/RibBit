#pragma once

#include "core/model/Identity.h"
#include "core/model/Pattern.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

namespace iconsequence {

/// One place in the playing order: the patterns that play together there, at most one for each row.
struct Column {
    std::array<std::optional<PatternId>, rowCount> patterns{};
    /// Stays the same when the column moves or gets other patterns.
    Identity identity{};

    /// A new column that holds this one pattern.
    static Column with(PatternId pattern, int row = 0)
    {
        Column column;
        column.at(row) = pattern;
        return column;
    }

    /// Throws std::out_of_range when there is no such row.
    std::optional<PatternId>& at(int row) { return patterns.at(static_cast<std::size_t>(row)); }
    const std::optional<PatternId>& at(int row) const { return patterns.at(static_cast<std::size_t>(row)); }

    bool isEmpty() const
    {
        return std::ranges::none_of(patterns, [](const auto& pattern) { return pattern.has_value(); });
    }
    bool holds(PatternId pattern) const { return std::ranges::find(patterns, pattern) != patterns.end(); }

    /// Compares what is saved, so not the identity.
    friend bool operator==(const Column& one, const Column& other) { return one.patterns == other.patterns; }
};

/// One slot of the playing order. Both count from 0.
struct OrderSlot {
    int place = 0; ///< The column.
    int row = 0;

    friend bool operator==(const OrderSlot&, const OrderSlot&) = default;
};

/// What all tracks hold in one column: the patterns of its rows below each other.
struct SlotGrid {
    std::array<TrackSlots, trackCount> slots{};

    /// Throws std::out_of_range when the position is outside the grid.
    Slot& at(SlotPosition position)
    {
        return slots.at(static_cast<std::size_t>(position.track)).at(static_cast<std::size_t>(position.step));
    }
    const Slot& at(SlotPosition position) const
    {
        return slots.at(static_cast<std::size_t>(position.track)).at(static_cast<std::size_t>(position.step));
    }

    /// Only the slots, because the sound thread must not make a whole pattern.
    void setRow(int row, const std::array<TrackSlots, tracksInPattern>& ofPattern)
    {
        std::ranges::copy(ofPattern, slots.begin() + row * tracksInPattern);
    }

    friend bool operator==(const SlotGrid&, const SlotGrid&) = default;
};

/// How many steps play before the first pattern break, from 0 to 32.
int playedStepCount(const SlotGrid& grid);

} // namespace iconsequence
