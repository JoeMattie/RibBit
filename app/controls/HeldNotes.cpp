#include "HeldNotes.h"

#include <algorithm>

namespace iconsequence {

HeldNotes::HeldNotes(LiveEngine& engineToUse) : engine(engineToUse) {}

Press HeldNotes::newPress()
{
    return Press{++pressCount};
}

void HeldNotes::sound(Press press, int track, const Note& note)
{
    if (engine.keyDown(track, note))
        at(track) = {.owner = press};
}

void HeldNotes::soundForABeat(Press press, PatternId pattern, SlotPosition position)
{
    if (engine.soundSlot(pattern, position))
        at(position.track) = {.owner = press};
}

void HeldNotes::letGo(Press press)
{
    if (press == Press::none)
        return;
    for (int track = 0; track < trackCount; ++track)
        if (at(track).owner == press)
            sendKeyUp(track);
}

int HeldNotes::commandsToLetGo(Press press) const
{
    if (press == Press::none)
        return 0;
    return static_cast<int>(std::ranges::count(tracks, press, &Track::owner));
}

void HeldNotes::sendKeyUp(int track)
{
    constexpr int millisecondsUntilNextTry = 20;
    at(track) = {.owesKeyUp = !engine.keyUp(track)};
    if (at(track).owesKeyUp)
        startTimer(millisecondsUntilNextTry);
}

void HeldNotes::timerCallback()
{
    stopTimer(); // Until sendKeyUp() is refused again.
    for (int track = 0; track < trackCount; ++track)
        if (at(track).owesKeyUp)
            sendKeyUp(track);
}

} // namespace iconsequence
