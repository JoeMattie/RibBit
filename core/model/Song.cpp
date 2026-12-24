#include "core/model/Song.h"

#include "core/support/Text.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace iconsequence {

const Pattern* Song::findPattern(PatternId id) const
{
    const auto found = std::ranges::find(patterns, id, &Pattern::id);
    return found == patterns.end() ? nullptr : &*found;
}

Pattern* Song::findPattern(PatternId id)
{
    const auto found = std::ranges::find(patterns, id, &Pattern::id);
    return found == patterns.end() ? nullptr : &*found;
}

const Instrument* Song::findInstrument(InstrumentNumber number) const
{
    const auto index = static_cast<std::size_t>(number.value() - InstrumentNumber::lowest);
    return index < instruments.size() ? &instruments[index] : nullptr;
}

namespace {

std::optional<std::string> findProblem(const Instrument& instrument)
{
    if (characterCount(instrument.name) > longestInstrumentName)
        return "The name of an instrument can have 40 characters at most.";
    for (const auto& [control, value] : instrument.controls)
        if (const auto* number = std::get_if<double>(&value); number && !std::isfinite(*number))
            return "The instrument setting \"" + control + "\" is not a number.";
    return std::nullopt;
}

} // namespace

bool haveSameIdentities(const Song& one, const Song& other)
{
    return std::ranges::equal(one.order, other.order, {}, &SongPlace::identity, &SongPlace::identity)
        && std::ranges::equal(one.patterns, other.patterns, {}, &Pattern::identity, &Pattern::identity);
}

std::vector<PatternId> patternsInOrder(const Song& song)
{
    return {song.order.begin(), song.order.end()};
}

Song makeNewSong()
{
    Song song;
    song.name = "New song";
    song.instruments.push_back({.name = "Instrument 1", .isDrum = false, .controls = {}});
    Pattern first;
    first.id = PatternId{1};
    song.patterns.push_back(first);
    song.order.push_back(PatternId{1});
    song.nextPatternId = PatternId{2};
    return song;
}

std::optional<std::string> findProblem(const Song& song)
{
    if (song.patterns.empty())
        return "A song needs at least one pattern.";
    if (song.order.empty())
        return "A song needs at least one pattern in its playing order.";
    if (song.instruments.empty())
        return "A song needs at least one instrument.";
    if (song.patterns.size() > mostPatterns)
        return "A song can have 100 patterns at most.";
    if (song.order.size() > mostOrderEntries)
        return "A song can have 500 positions at most.";
    if (song.instruments.size() > InstrumentNumber::highest)
        return "A song can hold 99 instruments at most.";

    if (characterCount(song.name) > longestSongName)
        return "The name of a song can have 100 characters at most.";
    if (characterCount(song.author) > longestAuthor)
        return "The author of a song can have 100 characters at most.";
    if (characterCount(song.comment) > longestComment)
        return "The comment of a song can have 1,000 characters at most.";

    for (const Instrument& instrument : song.instruments)
        if (auto problem = findProblem(instrument))
            return problem;

    std::set<PatternId> ids;
    std::set<Identity> identities;
    for (const Pattern& pattern : song.patterns) {
        if (!identities.insert(pattern.identity).second)
            return "A copied pattern has not got an identity of its own.";
        if (!ids.insert(pattern.id).second)
            return "Two patterns have the same number.";
        if (pattern.id >= song.nextPatternId)
            return "A pattern has a number that has not been given out yet.";
    }
    for (const SongPlace& place : song.order) {
        if (!ids.contains(place.pattern))
            return "The playing order names a pattern that does not exist.";
        if (!identities.insert(place.identity).second)
            return "A copied place in the playing order has not got an identity of its own.";
    }
    return std::nullopt;
}

} // namespace iconsequence
