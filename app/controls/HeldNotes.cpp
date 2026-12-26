#include "HeldNotes.h"

#include <algorithm>

namespace iconsequence {

namespace {
constexpr int millisecondsBetweenChecks = 10;
}

HeldNotes::HeldNotes(LiveEngine& engineToUse) : engine(engineToUse) {}

Press HeldNotes::newPress()
{
    return Press{++pressCount};
}

bool HeldNotes::isHeld(int track) const
{
    const auto isHeldAt = [this](int place) { return at(place).owner != Press::none && !at(place).endsAt; };
    return isHeldAt(track) || isHeldAt(trackCount + track);
}

void HeldNotes::sound(Press press, int track, const Note& note, Layer layer,
                      std::optional<std::chrono::milliseconds> atMost)
{
    Note alone = note;
    alone.glide = false; // Only the song glides. A note that is tried out starts at its own pitch.
    const bool isPreview = layer == Layer::preview;
    if (!(isPreview ? engine.previewDown(track, alone) : engine.keyDown(track, alone)))
        return;
    Place& place = at(isPreview ? trackCount + track : track);
    place = {.owner = press};
    if (atMost) {
        place.endsAt = LiveEngine::Clock::now() + *atMost;
        startTimer(millisecondsBetweenChecks);
    }
}

void HeldNotes::letGo(Press press)
{
    if (press == Press::none)
        return;
    for (int place = 0; place < placeCount; ++place)
        if (at(place).owner == press)
            sendKeyUp(place);
}

void HeldNotes::handOver(Press from, Press to)
{
    if (from == Press::none || to == Press::none)
        return;
    for (Place& place : places)
        if (place.owner == from)
            place = {.owner = to};
}

void HeldNotes::letGoOfAll()
{
    for (int place = 0; place < placeCount; ++place)
        if (at(place).owner != Press::none)
            sendKeyUp(place);
}

int HeldNotes::commandsToLetGo(Press press) const
{
    if (press == Press::none)
        return 0;
    return static_cast<int>(std::ranges::count(places, press, &Place::owner));
}

void HeldNotes::sendKeyUp(int place)
{
    const bool isSent = place < trackCount ? engine.keyUp(place) : engine.previewUp(place - trackCount);
    at(place) = {.owesKeyUp = !isSent};
    if (at(place).owesKeyUp)
        startTimer(millisecondsBetweenChecks);
}

void HeldNotes::timerCallback()
{
    const auto now = LiveEngine::Clock::now();
    bool mustCheckAgain = false;
    for (int place = 0; place < placeCount; ++place) {
        const Place& waiting = at(place);
        if (waiting.owesKeyUp || (waiting.endsAt && *waiting.endsAt <= now))
            sendKeyUp(place);
        mustCheckAgain = mustCheckAgain || waiting.owesKeyUp || waiting.endsAt;
    }
    if (!mustCheckAgain)
        stopTimer();
}

} // namespace iconsequence
