#pragma once

#include "core/model/Song.h"

#include <vector>

namespace iconsequence {

// Short ways for tests to write and read a song.

/// One slot of the whole grid. This place of the song must have a pattern in that row.
inline Slot& slotIn(Song& song, int place, SlotPosition position)
{
    return song.findPattern(song.order.at(place).at(rowOf(position.track)).value())->at(inPattern(position));
}

/// A place for each of these patterns, which stands alone in the first row.
inline std::vector<Column> inFirstRow(const std::vector<PatternId>& patterns)
{
    std::vector<Column> order;
    for (const PatternId pattern : patterns)
        order.push_back(Column::with(pattern));
    return order;
}

/// The pattern in the first row of every place. All places must have one.
inline std::vector<PatternId> firstRow(const Song& song)
{
    std::vector<PatternId> patterns;
    for (const Column& column : song.order)
        patterns.push_back(column.at(0).value());
    return patterns;
}

/// A new song with an empty pattern in each row of its only column.
inline Song songWithFourPatterns()
{
    Song song = makeNewSong();
    song.patterns.clear();
    for (int row = 0; row < rowCount; ++row) {
        song.order.front().at(row) = patternWithNumber(row);
        song.patterns.push_back({.id = patternWithNumber(row)});
    }
    return song;
}

/// A new song with only this pattern, which stands alone in the first row. Many tests need no more.
inline Song songOf(const Pattern& pattern)
{
    Song song = makeNewSong();
    song.patterns = {pattern};
    song.order = inFirstRow({pattern.id});
    return song;
}

} // namespace iconsequence
