#pragma once

namespace iconsequence::songs {

// How a whole song lies in a square picture: cut into blocks of the four rows of the Pattern Grid, one under the other.
// All lengths are in real pixels.
struct SongPictureLayout {
    int side = 0;         // Of the square
    int across = 1;       // Columns in each block
    int blocks = 1;       // The last one may have fewer columns.
    float slotWidth = 0;  // Of a chip with the space at its right
    float slotHeight = 0; // Of a chip with the space below it
    int blockSpace = 0;   // Between two blocks, on top of that
    int left = 0;         // Where the first column begins. The song lies in the middle of the square.
    int top = 0;
    bool hasDetails = false; // Whether the chips are large enough for their numbers and for the thin line on them

    // On whole pixels, so that the spaces between the chips are equally wide. In a block, each slot ends where the next
    // one begins. Rows count through all blocks.
    juce::Rectangle<int> slotAt(int column, int row) const;
};

// The blocks that give the largest chips. A chip always has the shape of those in the Pattern Grid, so some of the
// square can stay free. A unit of the page has this many pixels: 2 on a sharp screen.
SongPictureLayout songPictureLayout(int columns, int side, float pixelsInUnit);

} // namespace iconsequence::songs
