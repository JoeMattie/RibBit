#include "app.h"
#include "songs/Places.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <numeric>
#include <vector>

namespace iconsequence::songs {

namespace {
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
