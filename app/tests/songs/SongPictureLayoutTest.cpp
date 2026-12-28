#include "app.h"
#include "core/model/Pattern.h"
#include "songs/SongPictureLayout.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <limits>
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
           static_cast<float>(layout.blockSpace * (layout.blocks - 1));
}

// How large a chip of 39 x 23 becomes in this many columns per block, with a space of 2 between two blocks.
double sizeWith(int across, int columns)
{
    const int blocks = static_cast<int>(std::ceil(static_cast<double>(columns) / across));
    return std::min(1.0 / (across * 39), 1.0 / (blocks * 4 * 23 + (blocks - 1) * 2));
}

// The SONG window and the gallery grow with the window of the app, and a sharp screen has more pixels. The picture in a
// file is as large as the first of them on a sharp screen.
std::vector<Size> sizesInApp()
{
    std::vector<Size> sizes;
    for (const auto units : {468, 156})
        for (int percent = 100; percent <= 300; percent += 5)
            sizes.push_back({(units * percent + 50) / 100, static_cast<float>(percent) / 100});
    return sizes;
}

// The smallest and the largest of some lengths.
struct Range {
    int least = std::numeric_limits<int>::max(), most = 0;

    void add(int length)
    {
        least = std::min(least, length);
        most = std::max(most, length);
    }
};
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
            const auto song =
                layout.slotAt(0, 0).getUnion(layout.slotAt(layout.across - 1, layout.blocks * rowCount - 1));
            const juce::Rectangle<int> square{side, side};
            CHECK(square.contains(song));
            CHECK(std::abs(song.getX() - (side - song.getRight())) <= 1);
            CHECK(std::abs(song.getY() - (side - song.getBottom())) <= 1);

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
        }
}

TEST_CASE("the slots of a song picture differ by one pixel at most, and none touches the next one")
{
    constexpr int manyColumns = 1000;
    for (const auto size : sizesInApp())
        for (int columns = 1; columns <= manyColumns; ++columns) {
            const auto layout = layoutOf(columns, size);
            Range widths, heights;
            int wrongPlaces = 0; // Of slots that do not begin where the one before them ends
            for (int column = 0; column < layout.across; ++column) {
                const auto slot = layout.slotAt(column, 0);
                widths.add(slot.getWidth());
                wrongPlaces += layout.slotAt(column + 1, 0).getX() != slot.getRight();
            }
            const auto rows = layout.blocks * rowCount;
            for (int row = 0; row < rows; ++row) {
                const auto slot = layout.slotAt(0, row);
                heights.add(slot.getHeight());
                const auto space = (row + 1) % rowCount == 0 ? layout.blockSpace : 0;
                wrongPlaces += layout.slotAt(0, row + 1).getY() != slot.getBottom() + space;
            }
            CAPTURE(size.side);
            CAPTURE(columns);
            CHECK(widths.most - widths.least <= 1);
            CHECK(heights.most - heights.least <= 1);
            CHECK(widths.least > 0);
            CHECK(heights.least > 0);
            CHECK(wrongPlaces == 0);
        }
}

TEST_CASE("a song of 45 to 48 columns has slots of 39 pixels in the SONG window")
{
    for (int columns = 45; columns <= 48; ++columns) {
        CAPTURE(columns);
        const auto layout = layoutOf(columns, largePicture);
        for (int column = 0; column < layout.across; ++column)
            CHECK(layout.slotAt(column, 0).getWidth() == 39);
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
    CHECK(layout.blockSpace == 2);
    CHECK(layout.left == 0);
    CHECK(layout.top == 0);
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
