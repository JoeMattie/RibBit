#include "HeldNotes.h"

namespace iconsequence {

namespace {
constexpr int millisecondsBetweenChecks = 10;
}

HeldNotes::HeldNotes(LiveEngine& engineToUse) : engine(engineToUse) {}

Press HeldNotes::newPress()
{
    return Press{++pressCount};
}

void HeldNotes::sound(Press press, int track, const Note& note, Moment when)
{
    if (engine.keyDown(track, note, when))
        at(track) = {.owner = press};
}

void HeldNotes::soundFor(std::chrono::milliseconds length, Press press, int track, const Note& note)
{
    const Moment now = LiveEngine::Clock::now();
    if (!engine.keyDown(track, note, now))
        return;
    at(track) = {.owner = press, .endsAt = now + length};
    startTimer(millisecondsBetweenChecks);
}

void HeldNotes::letGo(Press press, Moment when)
{
    if (press == Press::none)
        return;
    for (int track = 0; track < trackCount; ++track)
        if (at(track).owner == press)
            sendKeyUp(track, when);
}

void HeldNotes::sendKeyUp(int track, Moment when)
{
    at(track) = {};
    if (engine.keyUp(track, when))
        return;
    at(track).owedKeyUp = when;
    startTimer(millisecondsBetweenChecks);
}

void HeldNotes::timerCallback()
{
    const auto now = LiveEngine::Clock::now();
    bool mustCheckAgain = false;
    for (int track = 0; track < trackCount; ++track) {
        const Track& waiting = at(track);
        if (waiting.owedKeyUp)
            sendKeyUp(track, *waiting.owedKeyUp);
        else if (waiting.endsAt && *waiting.endsAt <= now)
            sendKeyUp(track, now);
        mustCheckAgain = mustCheckAgain || waiting.owedKeyUp || waiting.endsAt;
    }
    if (!mustCheckAgain)
        stopTimer();
}

} // namespace iconsequence
