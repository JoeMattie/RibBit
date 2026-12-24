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
    const Track& there = tracks.at(static_cast<std::size_t>(track));
    return there.owner != Press::none && !there.endsAt;
}

void HeldNotes::sound(Press press, int track, const Note& note, std::optional<std::chrono::milliseconds> atMost)
{
    Note alone = note;
    alone.glide = false; // Only the song glides. A note that is tried out starts at its own pitch.
    if (!engine.keyDown(track, alone))
        return;
    at(track) = {.owner = press};
    if (atMost) {
        at(track).endsAt = LiveEngine::Clock::now() + *atMost;
        startTimer(millisecondsBetweenChecks);
    }
}

void HeldNotes::letGo(Press press)
{
    if (press == Press::none)
        return;
    for (int track = 0; track < trackCount; ++track)
        if (at(track).owner == press)
            sendKeyUp(track);
}

void HeldNotes::letGoOfAll()
{
    for (int track = 0; track < trackCount; ++track)
        if (at(track).owner != Press::none)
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
    at(track) = {.owesKeyUp = !engine.keyUp(track)};
    if (at(track).owesKeyUp)
        startTimer(millisecondsBetweenChecks);
}

void HeldNotes::timerCallback()
{
    const auto now = LiveEngine::Clock::now();
    bool mustCheckAgain = false;
    for (int track = 0; track < trackCount; ++track) {
        const Track& waiting = at(track);
        if (waiting.owesKeyUp || (waiting.endsAt && *waiting.endsAt <= now))
            sendKeyUp(track);
        mustCheckAgain = mustCheckAgain || waiting.owesKeyUp || waiting.endsAt;
    }
    if (!mustCheckAgain)
        stopTimer();
}

} // namespace iconsequence
