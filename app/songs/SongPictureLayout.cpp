#include "SongPictureLayout.h"
#include "../look/Look.h"
#include "core/model/Pattern.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::songs {

namespace {
using look::size::slotHeight, look::size::slotWidth; // In the Pattern Grid
constexpr int blockHeight = rowCount * slotHeight;
constexpr float spaceBetweenBlocks = 2.0f; // With chips as large as in the Pattern Grid
constexpr float mostStretch = 1.15f;
constexpr float leastHeightWithDetails = 11.0f; // In units of the page

struct Cut {
    int across = 1, blocks = 1;
    int side = 0;    // Of the smallest square that holds it with chips as large as in the Pattern Grid
    float width = 0; // How much of that square it fills from left to right, when it is stretched
};

Cut cutInto(int across, int columns)
{
    const int blocks = (columns + across - 1) / across;
    const int side = std::max(across * slotWidth, blocks * blockHeight);
    const auto stretched = static_cast<float>(across * slotWidth) * mostStretch;
    return {across, blocks, side, std::min(stretched, static_cast<float>(side))};
}

// The smaller that square, the larger the chips. Of two that are alike, the one that fills it better counts.
Cut bestCut(int columns)
{
    auto best = cutInto(1, columns);
    for (int across = 2; across <= columns; ++across)
        if (const auto cut = cutInto(across, columns);
            cut.side < best.side || (cut.side == best.side && cut.width > best.width))
            best = cut;
    return best;
}
} // namespace

SongPictureLayout songPictureLayout(int columns, int side, float pixelsInUnit)
{
    const auto cut = bestCut(columns);
    const auto square = static_cast<float>(side), scale = square / static_cast<float>(cut.side);
    const auto across = static_cast<float>(cut.across), rows = static_cast<float>(cut.blocks * rowCount);
    const auto blockSpace = std::round(spaceBetweenBlocks * scale); // Whole pixels, so that all are alike
    const auto allSpaces = blockSpace * static_cast<float>(cut.blocks - 1);
    const auto width = std::min(square / across, slotWidth * scale * mostStretch);
    const auto height = std::min((square - allSpaces) / rows, slotHeight * scale * mostStretch);
    return {.side = side,
            .across = cut.across,
            .blocks = cut.blocks,
            .slotWidth = width,
            .slotHeight = height,
            .blockSpace = blockSpace,
            .left = (square - width * across) / 2,
            .top = (square - height * rows - allSpaces) / 2,
            .hasDetails = height >= leastHeightWithDetails * pixelsInUnit};
}

} // namespace iconsequence::songs
