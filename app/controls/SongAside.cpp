#include "SongAside.h"
#include "HeardPlace.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

bool StateOfSong::MovedSelection::Side::has(const Selected& one) const
{
    return selected == one || std::ranges::find(passed, one) != passed.end();
}

SongAside::SongAside(Song song, std::optional<int> selectedRow) : edited(std::move(song))
{
    const auto now = snapshot();
    state.knownOrder = now->order;
    state.waitingPlayhead = startOfSong(*now);
    state.waitingPlace = identityAt(now->order, state.waitingPlayhead.place);
    state.shown = state.waitingPlayhead.place.value_or(0);
    state.chosenRow = selectedRow;
}

} // namespace iconsequence
