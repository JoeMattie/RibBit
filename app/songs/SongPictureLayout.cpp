#include "SongPictureLayout.h"
#include "../look/Look.h"
#include "core/model/Pattern.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::songs {

namespace {
using look::size::slotHeight, look::size::slotWidth; // In the Pattern Grid
constexpr int blockHeight = rowCount * slotHeight;
constexpr int spaceBetweenBlocks = 2;
constexpr float leastHeightWithDetails = 11.0f; // In units of the page

// With chips as large as in the Pattern Grid.
struct Cut {
    int across = 1, blocks = 1;

    int width() const { return across * slotWidth; }
    int height() const { return blocks * blockHeight + (blocks - 1) * spaceBetweenBlocks; }
    int side() const { return std::max(width(), height()); } // Of the smallest square that holds it
};

// The smaller that square, the larger the chips. Of two that are alike, the one that fills more of it is better.
bool isBetter(const Cut& one, const Cut& other)
{
    if (one.side() != other.side())
        return one.side() < other.side();
    return one.width() * one.height() > other.width() * other.height();
}

Cut bestCut(int columns)
{
    Cut best{.across = 1, .blocks = columns};
    for (int across = 2; across <= columns; ++across)
        if (const Cut cut{.across = across, .blocks = (columns + across - 1) / across}; isBetter(cut, best))
            best = cut;
    return best;
}

// A half always goes up. With juce::roundToInt it goes to the even number, and slots of 39 pixels that begin at a half
// have 38 and 40 by turns.
int wholePixels(float length)
{
    return static_cast<int>(std::floor(length + 0.5f));
}
} // namespace

SongPictureLayout songPictureLayout(int columns, int side, float pixelsInUnit)
{
    const auto cut = bestCut(columns);
    const auto square = static_cast<float>(side);
    // Whole pixels, so that all are alike. The chips get what these leave, so that nothing runs out of the square.
    const auto blockSpace = wholePixels(square * spaceBetweenBlocks / static_cast<float>(cut.side()));
    const auto allSpaces = blockSpace * (cut.blocks - 1);
    const auto scale = std::min(square / static_cast<float>(cut.width()),
                                static_cast<float>(side - allSpaces) / static_cast<float>(cut.blocks * blockHeight));
    const auto width = slotWidth * scale, height = slotHeight * scale;
    return {.side = side,
            .across = cut.across,
            .blocks = cut.blocks,
            .slotWidth = width,
            .slotHeight = height,
            .blockSpace = blockSpace,
            .left = (side - wholePixels(width * static_cast<float>(cut.across))) / 2,
            .top = (side - wholePixels(height * static_cast<float>(cut.blocks * rowCount)) - allSpaces) / 2,
            .hasDetails = height >= leastHeightWithDetails * pixelsInUnit};
}

juce::Rectangle<int> SongPictureLayout::slotAt(int column, int row) const
{
    const auto topOfRows = top + row / rowCount * blockSpace;
    return juce::Rectangle<int>::leftTopRightBottom(left + wholePixels(static_cast<float>(column) * slotWidth),
                                                    topOfRows + wholePixels(static_cast<float>(row) * slotHeight),
                                                    left + wholePixels(static_cast<float>(column + 1) * slotWidth),
                                                    topOfRows + wholePixels(static_cast<float>(row + 1) * slotHeight));
}

} // namespace iconsequence::songs
