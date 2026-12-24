#include "Places.h"

#include <iterator>

namespace iconsequence::songs {

Positions positionsOf(const Song& song)
{
    Positions positions;
    positions.reserve(song.order.size());
    for (const SongPlace& place : song.order)
        positions.push_back(place.identity);
    return positions;
}

OrderEdit findEdit(const Positions& before, const Positions& after)
{
    const auto start = std::ranges::mismatch(before, after);
    const auto oldEnd = std::make_reverse_iterator(start.in1);
    const auto newEnd = std::make_reverse_iterator(start.in2);
    const auto end = std::mismatch(before.rbegin(), oldEnd, after.rbegin(), newEnd);
    return {.place = static_cast<int>(start.in1 - before.begin()),
            .removed = static_cast<int>(oldEnd - end.first),
            .added = static_cast<int>(newEnd - end.second)};
}

std::optional<PlaceRange> groupAfter(const PlaceRange& group, const OrderEdit& edit)
{
    const auto shift = [&](int place) { return place - std::clamp(place - edit.place, 0, edit.removed); };
    const int first = shift(group.first);
    const int end = shift(group.last + 1);
    if (first == end)
        return std::nullopt;

    const int firstShift = edit.place <= first ? edit.added : 0;
    const int endShift = edit.place < end ? edit.added : 0;
    return PlaceRange{first + firstShift, end + endShift - 1};
}

PlaceRange groupAfterMove(const PlaceRange& group, int from, int to)
{
    if (group.contains(from) && group.contains(to))
        return group;
    const auto rest = groupAfter(group, {.place = from, .removed = 1});
    return rest ? *groupAfter(*rest, {.place = to, .added = 1}) : PlaceRange{to, to};
}

std::optional<PlaceRange> groupInNewOrder(const PlaceRange& group, const Positions& before, const Positions& after)
{
    const auto edit = findEdit(before, after);
    const int last = edit.place + edit.removed - 1;
    if (edit.removed == edit.added && edit.removed > 1) {
        const auto wasMoved = [&](int from, int to) {
            auto moved = before;
            moved.erase(moved.begin() + from);
            moved.insert(moved.begin() + to, before[static_cast<size_t>(from)]);
            return moved == after;
        };
        if (wasMoved(edit.place, last))
            return groupAfterMove(group, edit.place, last);
        if (wasMoved(last, edit.place))
            return groupAfterMove(group, last, edit.place);
    }
    return groupAfter(group, edit);
}

int placeAfterMove(int place, int from, int to)
{
    if (place == from)
        return to;
    if (place > from && place <= to)
        return place - 1;
    if (place < from && place >= to)
        return place + 1;
    return place;
}

} // namespace iconsequence::songs
