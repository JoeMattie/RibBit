#include "core/edit/NewPattern.h"

#include "core/edit/Refused.h"

#include <algorithm>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

bool isFree(const Song& song, PatternId id)
{
    const Pattern* pattern = song.findPattern(id);
    if (!pattern)
        return true;
    return pattern->slots == Pattern{}.slots
        && std::ranges::none_of(song.order, [id](const Column& column) { return column.holds(id); });
}

std::optional<PatternId> lowestFreeId(const Song& song)
{
    for (int number = 0; number < mostPatterns; ++number)
        if (const PatternId id = patternWithNumber(number); isFree(song, id))
            return id;
    return std::nullopt;
}

} // namespace

Status putNewPattern(Song& song, std::optional<PatternId>& slot, Pattern pattern)
{
    const auto id = lowestFreeId(song);
    if (!id)
        return refused("A song can have " + std::to_string(mostPatterns) + " patterns at most.");
    pattern.id = *id;
    pattern.identity = Identity();
    pattern.cameWithWriting = false;
    slot = id;
    if (Pattern* existing = song.findPattern(*id))
        *existing = std::move(pattern);
    else
        song.patterns.insert(std::ranges::upper_bound(song.patterns, *id, {}, &Pattern::id), std::move(pattern));
    return Done{};
}

} // namespace iconsequence
