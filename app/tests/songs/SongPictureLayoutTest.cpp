#include "core/model/Pattern.h"
#include "songs/SongPictureLayout.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>
#include <vector>

using namespace iconsequence;
using songs::songPictureLayout;

namespace {
// In real pixels, on a usual screen and on a sharp one.
struct Size {
    int side;
    float pixelsInUnit;
};
constexpr Size largePicture{468, 1}, sharpLargePicture{936, 2}, icon{156, 1}, sharpIcon{312, 2};
constexpr int longestSong = 500;

songs::SongPictureLayout layoutOf(int columns, Size size)
{
    return songPictureLayout(columns, size.side, size.pixelsInUnit);
}

float widthOf(const songs::SongPictureLayout& layout)
{
    return layout.slotWidth * static_cast<float>(layout.across);
}

float heightOf(const songs::SongPictureLayout& layout)
{
    return layout.slotHeight * static_cast<float>(layout.blocks * rowCount) +
           layout.blockSpace * static_cast<float>(layout.blocks - 1);
}

// How large a chip of 39 x 23 becomes in this many columns per block, with a space of 2 between two blocks.
double sizeWith(int across, int columns)
{
    const int blocks = static_cast<int>(std::ceil(static_cast<double>(columns) / across));
    return std::min(1.0 / (across * 39), 1.0 / (blocks * 4 * 23 + (blocks - 1) * 2));
}

// The pixels from one edge to another, when both lie on whole ones.
float pixelsBetween(float start, float end)
{
    return static_cast<float>(std::lround(end) - std::lround(start));
}
} // namespace

TEST_CASE("a song picture cuts the song so that its chips are as large as they can be")
{
    using Cut = std::tuple<int, int, int>; // Columns, columns in a block, blocks
    for (const auto& [columns, across, blocks] : std::vector<Cut>{{1, 1, 1},
                                                                  {4, 4, 1},
                                                                  {8, 4, 2},
                                                                  {11, 6, 2},
                                                                  {24, 8, 3},
                                                                  {32, 9, 4},
                                                                  {45, 11, 5},
                                                                  {60, 12, 5},
                                                                  {150, 19, 8},
                                                                  {500, 36, 14}}) {
        CAPTURE(columns);
        const auto layout = layoutOf(columns, largePicture);
        CHECK(layout.across == across);
        CHECK(layout.blocks == blocks);
    }
}

TEST_CASE("a song picture of any length holds the whole song, and no other cut gives larger chips")
{
    for (const auto size : {largePicture, sharpLargePicture, icon, sharpIcon})
        for (int columns = 1; columns <= longestSong; ++columns) {
            const auto side = size.side;
            CAPTURE(side);
            CAPTURE(columns);
            const auto layout = layoutOf(columns, size);
            CHECK(layout.side == side);
            CHECK(layout.across * layout.blocks >= columns);
            CHECK(layout.across * (layout.blocks - 1) < columns); // No block without a column

            // In the middle, and nothing outside.
            CHECK(layout.left > -0.001f);
            CHECK(layout.top > -0.001f);
            CHECK(2 * layout.left + widthOf(layout) == doctest::Approx(side));
            CHECK(2 * layout.top + heightOf(layout) == doctest::Approx(side));

            double largest = 0;
            for (int across = 1; across <= columns; ++across)
                largest = std::max(largest, sizeWith(across, columns));
            CHECK(sizeWith(layout.across, columns) == doctest::Approx(largest));

            // The spaces between the blocks are whole pixels, and that costs or gives a little.
            const auto ofLargest = layout.slotWidth / (39 * largest * side);
            CHECK(ofLargest > 0.97);
            CHECK(ofLargest < 1.03);
        }
}

TEST_CASE("the chips in a song picture of any length have the shape of those in the Pattern Grid")
{
    for (const auto size : {largePicture, sharpLargePicture, icon, sharpIcon})
        for (int columns = 1; columns <= longestSong; ++columns) {
            CAPTURE(size.side);
            CAPTURE(columns);
            const auto layout = layoutOf(columns, size);
            CHECK(layout.slotWidth / layout.slotHeight == doctest::Approx(39.0 / 23.0));

            // Whole pixels cost less than one of them, for each chip.
            float mostWrong = 0;
            for (int column = 0; column < layout.across; ++column) {
                const auto left = layout.left + static_cast<float>(column) * layout.slotWidth;
                mostWrong =
                    std::max(mostWrong, std::abs(pixelsBetween(left, left + layout.slotWidth) - layout.slotWidth));
            }
            for (int row = 0; row < layout.blocks * rowCount; ++row) {
                const auto top = layout.top + static_cast<float>(row) * layout.slotHeight +
                                 static_cast<float>(row / rowCount) * layout.blockSpace;
                mostWrong =
                    std::max(mostWrong, std::abs(pixelsBetween(top, top + layout.slotHeight) - layout.slotHeight));
            }
            CHECK(mostWrong < 1);
        }
}

TEST_CASE("only short songs leave much of their picture free")
{
    std::vector<int> withMuchFree;
    for (int columns = 1; columns <= longestSong; ++columns) {
        const auto layout = layoutOf(columns, largePicture);
        if (widthOf(layout) * heightOf(layout) < 0.82f * 468 * 468)
            withMuchFree.push_back(columns);
    }
    CHECK(withMuchFree == std::vector{1, 3, 4, 11, 12, 13, 14, 25, 26, 27});
}

TEST_CASE("60 columns have the chips of the Pattern Grid in the large song picture")
{
    const auto layout = layoutOf(60, largePicture);
    CHECK(layout.slotWidth == 39.0f);
    CHECK(layout.slotHeight == 23.0f);
    CHECK(layout.blockSpace == 2.0f);
    CHECK(layout.left == 0.0f);
    CHECK(layout.top == 0.0f);
}

TEST_CASE("the numbers and thin lines of a song picture go away when its chips get small")
{
    const auto longestWithDetails = [](Size size) {
        int longest = 0;
        for (int columns = 1; columns <= longestSong; ++columns)
            if (layoutOf(columns, size).hasDetails)
                longest = columns;
        return longest;
    };
    CHECK(longestWithDetails(largePicture) == 250);
    CHECK(longestWithDetails(sharpLargePicture) == 250);
    CHECK(longestWithDetails(icon) == 24);
    CHECK(longestWithDetails(sharpIcon) == 24);
    for (const int columns : {1, 24, 60, 150})
        CHECK(layoutOf(columns, largePicture).hasDetails);
}
