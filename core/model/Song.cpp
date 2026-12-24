#include "core/model/Song.h"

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
        return "A song can hold 999 patterns at most.";
    if (song.order.size() > mostOrderEntries)
        return "A song can play 999 patterns at most.";
    if (song.instruments.size() > InstrumentNumber::highest)
        return "A song can hold 99 instruments at most.";

    for (const Instrument& instrument : song.instruments)
        for (const auto& [control, value] : instrument.controls)
            if (!std::isfinite(value))
                return "The instrument setting \"" + control + "\" is not a number.";

    std::set<PatternId> ids;
    for (const Pattern& pattern : song.patterns) {
        if (!ids.insert(pattern.id).second)
            return "Two patterns have the same number.";
        if (pattern.id >= song.nextPatternId)
            return "A pattern has a number that has not been given out yet.";
    }
    if (!std::ranges::all_of(song.order, [&](PatternId id) { return ids.contains(id); }))
        return "The playing order names a pattern that does not exist.";
    return std::nullopt;
}

} // namespace iconsequence
