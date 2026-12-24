#include "core/edit/SongCommands.h"

#include "core/edit/Refused.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

Error noSuchPosition()
{
    return refused("There is no such position in the song.");
}

/// For a command that takes positions away.
Status checkPositionsLeft(const Song& song)
{
    if (song.order.empty())
        return refused("A song needs at least one position.");
    return Done{};
}

Error missingPattern()
{
    return refused("That pattern is no longer in the song.");
}

int positionCount(const Song& song)
{
    return static_cast<int>(song.order.size());
}

bool isPosition(const Song& song, int orderIndex)
{
    return orderIndex >= 0 && orderIndex < positionCount(song);
}

bool isNewId(PatternId id)
{
    return id >= lowestPatternId && id <= highestPatternId;
}

PatternId after(PatternId id)
{
    return PatternId{static_cast<std::uint32_t>(id) + 1};
}

bool hasRoomForPattern(const Song& song)
{
    return song.patterns.size() < patternLimit;
}

Error noRoomForPattern()
{
    return refused("A song can have " + std::to_string(patternLimit) + " patterns at most.");
}

/// Nothing would be lost by using this id for a new pattern, and the song would not grow too large.
bool isFree(const Song& song, PatternId id)
{
    const Pattern* pattern = song.findPattern(id);
    if (!pattern)
        return hasRoomForPattern(song);
    Pattern blank;
    blank.id = id;
    return *pattern == blank && std::ranges::find(song.order, id) == song.order.end();
}

std::optional<PatternId> lowestFreeId(const Song& song, const std::set<PatternId>& needed)
{
    for (PatternId id = lowestPatternId; isNewId(id); id = after(id))
        if (!needed.contains(id) && isFree(song, id))
            return id;
    return std::nullopt;
}

/// Puts a pattern in the song, in place of any that has the same id. Sorted patterns stay sorted,
/// but those of an opened song can be in any order.
void store(Song& song, Pattern pattern)
{
    song.nextPatternId = std::max(song.nextPatternId, after(pattern.id));
    if (Pattern* existing = song.findPattern(pattern.id)) {
        *existing = std::move(pattern);
        return;
    }
    const auto place = std::ranges::find_if(song.patterns, [&](const Pattern& other) { return other.id > pattern.id; });
    song.patterns.insert(place, std::move(pattern));
}

/// Plays a pattern at a new position, from 0 to the length of the order.
Status insertPosition(Song& song, int orderIndex, PatternId id)
{
    if (orderIndex < 0 || orderIndex > positionCount(song))
        return noSuchPosition();
    if (positionCount(song) >= mostPositions)
        return refused("A song can have " + std::to_string(mostPositions) + " positions at most.");
    song.order.insert(song.order.begin() + orderIndex, id);
    return Done{};
}

/// Gives a pattern a free id and plays it. Do both at once, or the id would still count as free.
/// It never takes an id that is needed, even when that pattern holds nothing and is not in the order.
Status addAndPlay(Song& song, int orderIndex, Pattern pattern, const std::set<PatternId>& needed)
{
    const auto id = lowestFreeId(song, needed);
    if (!id)
        return noRoomForPattern();
    pattern.id = *id;
    store(song, std::move(pattern));
    return insertPosition(song, orderIndex, *id);
}

Status copyAndPlay(
    Song& song, int orderIndex, const std::vector<PatternId>& group, std::optional<PatternId> nowPlaying)
{
    if (!std::ranges::all_of(group, [&](PatternId id) { return song.findPattern(id) != nullptr; }))
        return missingPattern();

    // A copy must not replace a pattern that is copied later, now or when the group is pasted again.
    std::set<PatternId> needed(group.begin(), group.end());
    if (nowPlaying)
        needed.insert(*nowPlaying);

    std::map<PatternId, PatternId> copies;
    for (const PatternId original : group) {
        const auto known = copies.find(original);
        const Status status = known == copies.end()
            ? addAndPlay(song, orderIndex, *song.findPattern(original), needed)
            : insertPosition(song, orderIndex, known->second);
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
        if (const Status status = insertPosition(song, orderIndex, id); !status)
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

Command setAuthor(std::string author)
{
    return {"Author", std::nullopt, [author = std::move(author)](Song& song) -> Status {
                song.author = author;
                return Done{};
            }};
}

Command setComment(std::string comment)
{
    return {"Comment", std::nullopt, [comment = std::move(comment)](Song& song) -> Status {
                song.comment = comment;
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

Command setMasterVolume(Volume volume)
{
    return {"Master volume", std::nullopt, [volume](Song& song) -> Status {
                song.masterVolume = volume;
                return Done{};
            }};
}

Command addPattern(int orderIndex, std::optional<PatternId> nowPlaying)
{
    return {"Add pattern", std::nullopt, [=](Song& song) -> Status {
                std::set<PatternId> needed;
                if (nowPlaying)
                    needed.insert(*nowPlaying);
                return addAndPlay(song, orderIndex, Pattern{}, needed);
            }};
}

Command copyPattern(PatternId pattern, int orderIndex, std::optional<PatternId> nowPlaying)
{
    return {"Copy pattern", std::nullopt,
        [=](Song& song) -> Status { return copyAndPlay(song, orderIndex, {pattern}, nowPlaying); }};
}

Command removePattern(PatternId pattern)
{
    return {"Remove pattern", std::nullopt, [pattern](Song& song) -> Status {
                if (std::erase_if(song.patterns, [=](const Pattern& other) { return other.id == pattern; }) == 0)
                    return missingPattern();
                std::erase(song.order, pattern);
                return checkPositionsLeft(song);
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
                if (!isPosition(song, orderIndex) || count < 1 || count > positionCount(song) - orderIndex)
                    return noSuchPosition();
                const auto first = song.order.begin() + orderIndex;
                song.order.erase(first, first + count);
                return checkPositionsLeft(song);
            }};
}

Command moveInOrder(int fromIndex, int toIndex)
{
    return {"Reorder song", std::nullopt, [=](Song& song) -> Status {
                if (!isPosition(song, fromIndex) || !isPosition(song, toIndex))
                    return noSuchPosition();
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
                if (!isPosition(song, orderIndex))
                    return noSuchPosition();
                if (!song.findPattern(pattern)) {
                    if (!isNewId(pattern))
                        return refused("Pattern numbers go from 00 to 99.");
                    if (!hasRoomForPattern(song))
                        return noRoomForPattern();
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

Command copyGroup(std::vector<PatternId> group, int orderIndex, std::optional<PatternId> nowPlaying)
{
    return {"Paste copies", std::nullopt, [orderIndex, nowPlaying, group = std::move(group)](Song& song) -> Status {
                return group.empty() ? emptyGroup() : copyAndPlay(song, orderIndex, group, nowPlaying);
            }};
}

} // namespace iconsequence
