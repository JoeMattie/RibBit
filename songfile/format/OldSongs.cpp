#include "songfile/format/OldSongs.h"

#include <cstddef>
#include <optional>

namespace iconsequence {

namespace {

constexpr int oldRowCount = (oldTrackCount + tracksInPattern - 1) / tracksInPattern;
static_assert(trackCount >= oldTrackCount);
static_assert((highestOldPatternNumber + 1) * oldRowCount <= mostPatterns);

Pattern partOf(const OldPattern& old, int row)
{
    Pattern part;
    for (int track = 0; track < tracksInPattern; ++track)
        if (const int oldTrack = row * tracksInPattern + track; oldTrack < oldTrackCount)
            part.slots[static_cast<std::size_t>(track)] = old[static_cast<std::size_t>(oldTrack)];
    return part;
}

} // namespace

void takeOldPatterns(Song& song, std::map<int, OldPattern> patterns, const std::vector<int>& order)
{
    for (const int number : order)
        patterns.try_emplace(number);

    std::map<int, Column> columns;
    const auto add = [&](Pattern pattern, std::optional<PatternId>& slot) {
        pattern.id = patternWithNumber(static_cast<int>(song.patterns.size()));
        slot = pattern.id;
        song.patterns.push_back(pattern);
    };
    for (const auto& [number, old] : patterns) {
        Column& column = columns[number];
        for (int row = 0; row < oldRowCount; ++row)
            if (const Pattern part = partOf(old, row); part.slots != Pattern{}.slots)
                add(part, column.at(row));
        if (column.isEmpty())
            add({}, column.at(0));
    }
    for (const int number : order) {
        song.order.push_back(columns.at(number));
        song.order.back().identity = Identity();
    }
}

} // namespace iconsequence
