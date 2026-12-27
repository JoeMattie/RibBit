#pragma once

namespace iconsequence::songs {

// How far the song is scrolled, in units from its left edge. The person can leave it anywhere. What scrolls it for
// them, such as the arrow buttons and the music, stops only where restWith() says:
//
//   at the start   the first column is whole at the left edge, and the last one in view is cut off
//   at the end     the last place is whole at the right edge
//   in between     equally much of a column shows on either side of the whole ones
//
// So where there is more, a column is always cut off.
struct Scrolling {
    int places = 0; // The columns, and behind them the place where a pattern can be dropped.
    int window = 0; // The width that shows.

    // With this place as the first whole one, or as near to that as the ends of the song allow.
    int restWith(int firstWhole) const;

    // One screenful to the left with -1 or to the right with 1. One column stays, to keep your bearings.
    int restAfterPage(int position, int way) const;
    // Shows this place as a whole, with one more beside it. Stays at this position if it is whole there.
    int restToShow(int place, int position, bool withWhatComesNext) const;

    bool isWhole(int place, int position) const;

private:
    int wholeInWindow() const;
};

} // namespace iconsequence::songs
