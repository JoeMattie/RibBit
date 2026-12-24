#pragma once

#include <algorithm>
#include <optional>
#include <vector>

// A place is where a position stands in the song's order. Places count from 0. On screen they count from 1.
namespace iconsequence::songs {

// Neighbouring places, with both ends included.
struct PlaceRange {
    int first = 0;
    int last = 0;

    static PlaceRange between(int a, int b) { return {std::min(a, b), std::max(a, b)}; }

    int size() const { return last - first + 1; }
    bool contains(int place) const { return place >= first && place <= last; }

    friend bool operator==(const PlaceRange&, const PlaceRange&) = default;
};

// At this place, some positions were taken out and some were put in.
struct OrderEdit {
    int place = 0;
    int removed = 0;
    int added = 0;

    friend bool operator==(const OrderEdit&, const OrderEdit&) = default;
};

// The positions of an order. Pattern numbers cannot tell two positions apart that play the same pattern.
using Positions = std::vector<Identity>;
Positions positionsOf(const Song&);

// What changed between two orders.
OrderEdit findEdit(const Positions& before, const Positions& after);

// Where a group is after an edit. It grows only when something is added between its own positions.
// Empty when all of them were taken out.
std::optional<PlaceRange> groupAfter(const PlaceRange& group, const OrderEdit& edit);

// The same for one position that was dragged. A group of one goes with its position.
PlaceRange groupAfterMove(const PlaceRange& group, int from, int to);

// Where a group is after a change made elsewhere, such as undo, of which only the two orders are known.
std::optional<PlaceRange> groupInNewOrder(const PlaceRange& group, const Positions& before, const Positions& after);

// Places, and the order in which they were chosen, so that they go on naming the same positions in a later one.
struct FollowedPlaces {
    std::optional<PlaceRange> places;
    Positions positions;

    std::optional<PlaceRange> in(const Song& song) const
    {
        return places ? groupInNewOrder(*places, positions, positionsOf(song)) : std::nullopt;
    }
};

// Where a position is after another one, or itself, was dragged. Swap `from` and `to` to ask the opposite:
// which position now stands at this place.
int placeAfterMove(int place, int from, int to);

} // namespace iconsequence::songs
