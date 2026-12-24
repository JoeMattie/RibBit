#include "core/edit/SongCommands.h"

#include "core/edit/Refused.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

Error noSuchPlace()
{
    return refused("There is no such place in the song.");
}

Error missingPattern()
{
    return refused("That pattern is no longer in the song.");
}

int placeCount(const Song& song)
{
    return static_cast<int>(song.order.size());
}

bool isPlace(const Song& song, int orderIndex)
{
    return orderIndex >= 0 && orderIndex < placeCount(song);
}

bool isNewId(PatternId id)
{
    return id >= lowestPatternId && id <= highestPatternId;
}

PatternId after(PatternId id)
{
    return PatternId{static_cast<std::uint32_t>(id) + 1};
}

/// Nothing would be lost by using this id for a new pattern.
bool isFree(const Song& song, PatternId id)
{
    const Pattern* pattern = song.findPattern(id);
    if (!pattern)
        return true;
    Pattern blank;
    blank.id = id;
    return *pattern == blank && std::ranges::find(song.order, id) == song.order.end();
}

std::optional<PatternId> lowestFreeId(const Song& song)
{
    for (PatternId id = lowestPatternId; isNewId(id); id = after(id))
        if (isFree(song, id))
            return id;
    return std::nullopt;
}

/// Puts a pattern in the song, in place of any that has the same id. Patterns stay sorted by id.
void store(Song& song, Pattern pattern)
{
    song.nextPatternId = std::max(song.nextPatternId, after(pattern.id));
    if (Pattern* existing = song.findPattern(pattern.id)) {
        *existing = std::move(pattern);
        return;
    }
    const auto place = std::ranges::upper_bound(song.patterns, pattern.id, {}, &Pattern::id);
    song.patterns.insert(place, std::move(pattern));
}

/// Plays a pattern at a place from 0 to the length of the order.
Status insertPlace(Song& song, int orderIndex, PatternId id)
{
    if (orderIndex < 0 || orderIndex > placeCount(song))
        return noSuchPlace();
    if (placeCount(song) >= mostPositions)
        return refused("A song can have " + std::to_string(mostPositions) + " positions at most.");
    song.order.insert(song.order.begin() + orderIndex, id);
    return Done{};
}

/// Gives a pattern a free id and plays it. Do both at once, or the id would still count as free.
Status addAndPlay(Song& song, int orderIndex, Pattern pattern)
{
    const auto id = lowestFreeId(song);
    if (!id)
        return refused("All pattern numbers from 00 to 99 are in use.");
    pattern.id = *id;
    store(song, std::move(pattern));
    return insertPlace(song, orderIndex, *id);
}

Status copyAndPlay(Song& song, int orderIndex, const std::vector<PatternId>& group)
{
    std::map<PatternId, PatternId> copies;
    for (const PatternId original : group) {
        const auto known = copies.find(original);
        const Pattern* pattern = song.findPattern(original);
        if (!pattern)
            return missingPattern();
        const Status status = known == copies.end() ? addAndPlay(song, orderIndex, *pattern)
                                                    : insertPlace(song, orderIndex, known->second);
        if (!status)
            return status;
        copies.emplace(original, song.order.at(orderIndex));
        ++orderIndex;
    }
    return Done{};
}

Status playAgain(Song& song, int orderIndex, const std::vector<PatternId>& group)
{
    for (const PatternId id : group) {
        if (!song.findPattern(id))
            return missingPattern();
        if (const Status status = insertPlace(song, orderIndex, id); !status)
            return status;
        ++orderIndex;
    }
    return Done{};
}

Error emptyGroup()
{
    return refused("There is nothing to paste. Copy some positions first.");
}

} // namespace

Command renameSong(std::string name)
{
    return {"Rename song", std::nullopt, [name = std::move(name)](Song& song) -> Status {
                song.name = name;
                return Done{};
            }};
}

Command setTempo(Tempo tempo)
{
    return {"Tempo", std::nullopt, [tempo](Song& song) -> Status {
                song.tempo = tempo;
                return Done{};
            }};
}

Command setShuffle(Shuffle shuffle)
{
    return {"Shuffle", std::nullopt, [shuffle](Song& song) -> Status {
                song.shuffle = shuffle;
                return Done{};
            }};
}

Command setTrackVolume(int track, Volume volume)
{
    return {"Track volume", std::nullopt, [track, volume](Song& song) -> Status {
                if (track < 0 || track >= trackCount)
                    return refused("There is no such track.");
                song.tracks.at(track).volume = volume;
                return Done{};
            }};
}

Command addPattern(int orderIndex)
{
    return {"Add pattern", std::nullopt,
        [orderIndex](Song& song) -> Status { return addAndPlay(song, orderIndex, Pattern{}); }};
}

Command copyPattern(PatternId pattern, int orderIndex)
{
    return {"Copy pattern", std::nullopt,
        [=](Song& song) -> Status { return copyAndPlay(song, orderIndex, {pattern}); }};
}

Command removePattern(PatternId pattern)
{
    return {"Remove pattern", std::nullopt, [pattern](Song& song) -> Status {
                if (std::erase_if(song.patterns, [=](const Pattern& other) { return other.id == pattern; }) == 0)
                    return missingPattern();
                std::erase(song.order, pattern);
                return Done{};
            }};
}

Command insertInOrder(int orderIndex, PatternId pattern)
{
    return {"Add to song", pattern,
        [=](Song& song) -> Status { return playAgain(song, orderIndex, {pattern}); }};
}

Command removeFromOrder(int orderIndex, int count)
{
    return {"Remove from song", std::nullopt, [=](Song& song) -> Status {
                if (!isPlace(song, orderIndex) || count < 1 || count > placeCount(song) - orderIndex)
                    return noSuchPlace();
                const auto first = song.order.begin() + orderIndex;
                song.order.erase(first, first + count);
                return Done{};
            }};
}

Command moveInOrder(int fromIndex, int toIndex)
{
    return {"Reorder song", std::nullopt, [=](Song& song) -> Status {
                if (!isPlace(song, fromIndex) || !isPlace(song, toIndex))
                    return noSuchPlace();
                const auto from = song.order.begin() + fromIndex;
                const auto to = song.order.begin() + toIndex;
                if (from < to)
                    std::rotate(from, from + 1, to + 1);
                else
                    std::rotate(to, from, from + 1);
                return Done{};
            }};
}

Command setInOrder(int orderIndex, PatternId pattern)
{
    return {"Choose pattern", std::nullopt, [=](Song& song) -> Status {
                if (!isPlace(song, orderIndex))
                    return noSuchPlace();
                if (!song.findPattern(pattern)) {
                    if (!isNewId(pattern))
                        return refused("Pattern numbers go from 00 to 99.");
                    Pattern blank;
                    blank.id = pattern;
                    store(song, std::move(blank));
                }
                song.order.at(orderIndex) = pattern;
                return Done{};
            }};
}

Command insertGroupInOrder(int orderIndex, std::vector<PatternId> group)
{
    return {"Paste patterns", std::nullopt, [orderIndex, group = std::move(group)](Song& song) -> Status {
                return group.empty() ? emptyGroup() : playAgain(song, orderIndex, group);
            }};
}

Command copyGroup(std::vector<PatternId> group, int orderIndex)
{
    return {"Paste copies", std::nullopt, [orderIndex, group = std::move(group)](Song& song) -> Status {
                return group.empty() ? emptyGroup() : copyAndPlay(song, orderIndex, group);
            }};
}

} // namespace iconsequence
