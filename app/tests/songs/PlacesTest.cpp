#include "app.h"
#include "songs/Places.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <numeric>
#include <vector>

namespace iconsequence::songs {

namespace {
// Each number stands for one position, whatever it plays.
Positions positions(const std::vector<int>& numbers)
{
    static std::map<int, Identity> known;
    Positions result;
    for (const int number : numbers)
        result.push_back(known[number]);
    return result;
}

OrderEdit editBetween(const std::vector<int>& before, const std::vector<int>& after)
{
    return findEdit(positions(before), positions(after));
}

// What std::rotate does to a row of numbered positions.
std::vector<int> moved(int count, int from, int to)
{
    std::vector<int> row(static_cast<size_t>(count));
    std::iota(row.begin(), row.end(), 0);
    if (from < to)
        std::rotate(row.begin() + from, row.begin() + from + 1, row.begin() + to + 1);
    else
        std::rotate(row.begin() + to, row.begin() + from, row.begin() + from + 1);
    return row;
}
} // namespace

TEST_CASE("the edit between two orders is found")
{
    CHECK(editBetween({1, 2, 3}, {1, 2, 3}) == OrderEdit{3, 0, 0});
    CHECK(editBetween({1, 2, 3}, {1, 9, 2, 3}) == OrderEdit{1, 0, 1});
    CHECK(editBetween({1, 2, 3}, {2, 3}) == OrderEdit{0, 1, 0});
    CHECK(editBetween({1, 2, 3}, {1, 2}) == OrderEdit{2, 1, 0});
    CHECK(editBetween({1, 2, 3}, {1, 7, 3}) == OrderEdit{1, 1, 1});
    CHECK(editBetween({1}, {}) == OrderEdit{0, 1, 0});
}

TEST_CASE("a group follows its positions")
{
    const PlaceRange group{2, 4};
    struct Example {
        OrderEdit edit;
        std::optional<PlaceRange> expected;
    };
    const std::vector<Example> examples{
        {{0, 0, 1}, PlaceRange{3, 5}}, // Added before it
        {{2, 0, 2}, PlaceRange{4, 6}}, // Added right before it
        {{3, 0, 1}, PlaceRange{2, 5}}, // Added between its positions
        {{5, 0, 3}, PlaceRange{2, 4}}, // Added right after it
        {{0, 1, 0}, PlaceRange{1, 3}}, // Taken out before it
        {{4, 1, 0}, PlaceRange{2, 3}}, // Its last one taken out
        {{1, 2, 0}, PlaceRange{1, 2}}, // Taken out across its start
        {{2, 3, 0}, std::nullopt},     // All of it taken out
        {{0, 9, 0}, std::nullopt},     // And more
        {{2, 1, 1}, PlaceRange{3, 4}}, // Its first one replaced by another
        {{2, 3, 3}, std::nullopt},     // All of it replaced
        {{5, 0, 0}, group},            // Nothing changed
    };
    for (const auto& [edit, expected] : examples) {
        CAPTURE(edit.place);
        CAPTURE(edit.removed);
        CAPTURE(edit.added);
        CHECK(groupAfter(group, edit) == expected);
    }
}

TEST_CASE("a group follows a dragged position")
{
    const PlaceRange group{2, 4};
    CHECK(groupAfterMove(group, 2, 4) == group);            // Within the group
    CHECK(groupAfterMove(group, 3, 0) == PlaceRange{3, 4}); // Out of it, to the left
    CHECK(groupAfterMove(group, 3, 6) == PlaceRange{2, 3}); // Out of it, to the right
    CHECK(groupAfterMove(group, 0, 3) == PlaceRange{1, 4}); // Into the middle, from the left
    CHECK(groupAfterMove(group, 6, 3) == PlaceRange{2, 5}); // Into the middle, from the right
    CHECK(groupAfterMove(group, 0, 7) == PlaceRange{1, 3}); // Over it
    CHECK(groupAfterMove(PlaceRange{3, 3}, 3, 0) == PlaceRange{0, 0});
}

TEST_CASE("a group follows a drag that can only be seen from the two orders, as after undo")
{
    const std::vector<int> before{1, 2, 3, 4, 5, 6, 7, 8};
    const PlaceRange group{2, 4};
    const int count = static_cast<int>(before.size());
    for (int from = 0; from < count; ++from)
        for (int to = 0; to < count; ++to) {
            if (std::abs(from - to) == 1)
                continue; // Two neighbours changed places. Either may have been the one that was dragged.
            auto after = before;
            after.erase(after.begin() + from);
            after.insert(after.begin() + to, before[static_cast<size_t>(from)]);
            CAPTURE(from);
            CAPTURE(to);
            CHECK(groupInNewOrder(group, positions(before), positions(after)) == groupAfterMove(group, from, to));
        }
    CHECK(groupInNewOrder(group, positions(before), positions({1, 2, 9, 10, 11, 6, 7, 8})) == std::nullopt);
    CHECK(groupInNewOrder(group, positions(before), positions({1, 2, 6, 7, 8})) == std::nullopt);
}

TEST_CASE("every position is found again after any move")
{
    constexpr int count = 6;
    for (int from = 0; from < count; ++from)
        for (int to = 0; to < count; ++to) {
            const auto row = moved(count, from, to);
            for (int place = 0; place < count; ++place) {
                CHECK(row[static_cast<size_t>(placeAfterMove(place, from, to))] == place);
                CHECK(placeAfterMove(place, to, from) == row[static_cast<size_t>(place)]);
            }
        }
}

} // namespace iconsequence::songs
