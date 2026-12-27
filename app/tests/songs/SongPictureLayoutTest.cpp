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

// How large a chip becomes in this many columns per block, when it keeps the shape of 39 x 23.
double sizeWith(int across, int columns)
{
    const int blocks = static_cast<int>(std::ceil(static_cast<double>(columns) / across));
    return std::min(1.0 / (across * 39), 1.0 / (blocks * 4 * 23));
}
} // namespace

TEST_CASE("a song picture cuts the song so that its chips are as large as they can be")
{
    using Cut = std::tuple<int, int, int>; // Columns, columns in a block, blocks
    for (const auto& [columns, across, blocks] :
         std::vector<Cut>{{1, 1, 1}, {8, 4, 2}, {24, 8, 3}, {60, 12, 5}, {150, 19, 8}, {500, 34, 15}}) {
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

            // Stretched by 15 percent at most, and never squeezed. Only the spaces between the blocks take some height.
            const auto across = layout.slotWidth / (39 * largest * side);
            const auto down = layout.slotHeight / (23 * largest * side);
            CHECK(across > 0.9999);
            CHECK(across < 1.1501);
            CHECK(down > 0.96);
            CHECK(down < 1.1501);
        }
}

TEST_CASE("only few lengths leave a strip of a song picture free")
{
    std::vector<int> withStrip;
    for (int columns = 1; columns <= longestSong; ++columns) {
        const auto layout = layoutOf(columns, largePicture);
        if (std::max(layout.left, layout.top) > 0.5f)
            withStrip.push_back(columns);
    }
    CHECK(withStrip == std::vector{1, 2, 3, 4, 5, 6, 7, 8, 11, 12, 13, 14, 25, 26, 27, 66, 67, 68, 69, 70});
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
    CHECK(longestWithDetails(icon) == 27);
    CHECK(longestWithDetails(sharpIcon) == 27);
    for (const int columns : {1, 24, 60, 150})
        CHECK(layoutOf(columns, largePicture).hasDetails);
}
