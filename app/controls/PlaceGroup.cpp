#include "PlaceGroup.h"

#include <algorithm>

namespace iconsequence {

namespace {

using Identities = std::vector<Identity>;

bool holds(const Identities& all, const Identity& one)
{
    return std::ranges::find(all, one) != all.end();
}

/// The places that are in both orders, in the order of the first.
Identities commonPlaces(const std::vector<SongPlace>& order, const std::vector<SongPlace>& other)
{
    Identities common;
    for (const SongPlace& place : order)
        if (std::ranges::find(other, place.identity, &SongPlace::identity) != other.end())
            common.push_back(place.identity);
    return common;
}

/// The one place that was dragged, if that is all that happened. Both lists hold the same places.
/// Of two neighbours that have swapped, it is the one outside the group.
std::optional<Identity> draggedPlace(const Identities& before, const Identities& after, const Identities& members)
{
    if (before == after)
        return std::nullopt;
    const auto first = std::ranges::mismatch(before, after).in1 - before.begin();
    const auto last = before.rend() - std::mismatch(before.rbegin(), before.rend(), after.rbegin()).first - 1;

    Identities toTheRight = before;
    std::rotate(toTheRight.begin() + first, toTheRight.begin() + first + 1, toTheRight.begin() + last + 1);
    Identities toTheLeft = before;
    std::rotate(toTheLeft.begin() + first, toTheLeft.begin() + last, toTheLeft.begin() + last + 1);

    const Identity firstPlace = before[static_cast<std::size_t>(first)];
    const Identity lastPlace = before[static_cast<std::size_t>(last)];
    const bool isEither = toTheRight == after && toTheLeft == after;
    if (toTheRight == after && !(isEither && holds(members, firstPlace)))
        return firstPlace;
    return toTheLeft == after ? std::optional(lastPlace) : std::nullopt;
}

int placeOf(const Identity& identity, const std::vector<SongPlace>& order)
{
    return static_cast<int>(std::ranges::find(order, identity, &SongPlace::identity) - order.begin());
}

/// From the first of these places to the last.
PlaceRange spanOf(const Identities& members, const std::vector<SongPlace>& order)
{
    std::vector<int> places;
    for (const Identity& member : members)
        places.push_back(placeOf(member, order));
    const auto [first, last] = std::ranges::minmax(places);
    return {first, last};
}

} // namespace

bool areSamePlaces(const std::vector<SongPlace>& one, const std::vector<SongPlace>& other)
{
    return std::ranges::equal(one, other, {}, &SongPlace::identity, &SongPlace::identity);
}

std::optional<PlaceRange> groupAfterEdit(const PlaceRange& group, const std::vector<SongPlace>& before,
                                         const std::vector<SongPlace>& after)
{
    const Identities kept = commonPlaces(before, after);
    Identities members;
    for (int place = group.first; place <= group.last; ++place)
        if (const Identity member = before.at(static_cast<std::size_t>(place)).identity; holds(kept, member))
            members.push_back(member);
    if (members.empty())
        return std::nullopt;

    const auto dragged = draggedPlace(kept, commonPlaces(after, before), members);
    if (!dragged || !holds(members, *dragged) || members.size() == 1)
        return spanOf(members, after);

    Identities others = members;
    std::erase(others, *dragged);
    const PlaceRange rest = spanOf(others, after);
    const bool staysInside = contains({rest.first - 1, rest.last + 1}, placeOf(*dragged, after));
    return staysInside ? spanOf(members, after) : rest;
}

} // namespace iconsequence
