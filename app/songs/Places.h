#pragma once

namespace iconsequence::songs {

// Where a position of the song is after another one, or itself, was dragged. Swap `from` and `to` to ask the
// opposite: which position now stands at this place.
int placeAfterMove(int place, int from, int to);

} // namespace iconsequence::songs
