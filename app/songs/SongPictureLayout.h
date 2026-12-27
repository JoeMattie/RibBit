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
    float blockSpace = 0; // Between two blocks, on top of that
    float left = 0;       // Where the first column begins. The song lies in the middle of the square.
    float top = 0;
    bool hasDetails = false; // Whether the chips are large enough for their numbers and for the thin line on them
};

// The blocks that give the largest chips in the shape of those in the Pattern Grid. The chips are then stretched, but
// not by more than 15 percent, to fill the square. A unit of the page has this many pixels: 2 on a sharp screen.
SongPictureLayout songPictureLayout(int columns, int side, float pixelsInUnit);

} // namespace iconsequence::songs
