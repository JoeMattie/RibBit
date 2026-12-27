#pragma once

namespace iconsequence::songs {

// How far the song is scrolled, in units from its left edge, and where it comes to rest. Only restWith() says where:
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

    // The next one from any position, onwards in the way that the song was going: to the left below 0, to the right
    // above it. With 0, the closest rest that keeps every place that is whole now.
    int restAfter(int position, int way) const;
    // One screenful to the left with -1 or to the right with 1. One column stays, to keep your bearings.
    int restAfterPage(int position, int way) const;
    // Shows this place as a whole, with one more beside it. Stays at this position if it is whole there.
    int restToShow(int place, int position, bool withWhatComesNext) const;

    bool isWhole(int place, int position) const;

private:
    int wholeInWindow() const;
};

} // namespace iconsequence::songs
