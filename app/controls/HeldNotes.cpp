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
    const auto isHeldAt = [this](int place) { return !at(place).owners.empty() && !at(place).endsAt; };
    return isHeldAt(track) || isHeldAt(trackCount + track);
}

void HeldNotes::sound(Press press, int track, const Note& note, Layer layer,
                      std::optional<std::chrono::milliseconds> atMost, bool joins, bool replacesHeldKey)
{
    Note alone = note;
    alone.glide = false; // Only the song glides. A note that is tried out starts at its own pitch.
    const bool isPreview = layer == Layer::preview;
    if (!(isPreview ? engine.previewDown(track, alone) : engine.keyDown(track, alone)))
        return;
    Place& place = at(isPreview ? trackCount + track : track);
    const bool samePitch = !place.owners.empty() && place.pitch == note.pitch;
    if (atMost && samePitch && !place.endsAt && !replacesHeldKey)
        return; // A preview beside a held key leaves the key in its place.
    if (joins && samePitch && !place.endsAt) {
        if (std::ranges::find(place.owners, press) == place.owners.end())
            place.owners.push_back(press);
    } else {
        place.owners = {press};
    }
    place.pitch = note.pitch;
    place.endsAt.reset();
    place.owesKeyUp = false;
    if (atMost) {
        place.endsAt = LiveEngine::Clock::now() + *atMost;
        startTimer(millisecondsBetweenChecks);
    }
}

void HeldNotes::soundTogether(const std::vector<Press>& keys, int track, const Note& note, bool startsAgain,
                              std::optional<std::uint32_t> visit)
{
    Place& place = at(track);
    const bool goesOn = !startsAgain && !place.owners.empty() && !place.endsAt && place.pitch == note.pitch;
    if (!goesOn) {
        Note alone = note;
        alone.glide = false;
        if (!engine.keyDown(track, alone, visit))
            return;
    } else if (note.arp) {
        engine.keyChord(track, *note.arp);
    }
    place = {.owners = keys, .pitch = note.pitch};
}

void HeldNotes::record(Press press, int track, const Note& note, std::optional<std::uint32_t> visit)
{
    if (engine.keyDown(track, note, visit))
        at(track) = {.owners = {press}, .pitch = note.pitch};
}

void HeldNotes::letGo(Press press, std::optional<std::uint32_t> visit)
{
    if (press == Press::none)
        return;
    for (int place = 0; place < placeCount; ++place) {
        Place& here = at(place);
        const auto found = std::ranges::find(here.owners, press);
        if (found == here.owners.end())
            continue;
        here.owners.erase(found);
        if (here.owners.empty())
            sendKeyUp(place, visit);
    }
}

void HeldNotes::letGoOfAll()
{
    for (int place = 0; place < placeCount; ++place)
        if (!at(place).owners.empty())
            sendKeyUp(place);
}

int HeldNotes::commandsToLetGo(Press press) const
{
    if (press == Press::none)
        return 0;
    return static_cast<int>(std::ranges::count_if(
        places, [press](const Place& place) { return place.owners.size() == 1 && place.owners.front() == press; }));
}

bool HeldNotes::hasOwners() const
{
    return std::ranges::any_of(places, [](const Place& place) { return !place.owners.empty(); });
}

void HeldNotes::sendKeyUp(int place, std::optional<std::uint32_t> visit)
{
    const bool isSent = place < trackCount ? engine.keyUp(place, visit) : engine.previewUp(place - trackCount);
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
        bool& isOwedInBackground = placesInBackground.at(static_cast<std::size_t>(place)).owesKeyUp;
        if (isOwedInBackground)
            isOwedInBackground = !engine.letGoInBackground(place % trackCount,
                                                           place < trackCount ? Layer::main : Layer::preview);
        mustCheckAgain = mustCheckAgain || waiting.owesKeyUp || waiting.endsAt || isOwedInBackground;
    }
    if (!mustCheckAgain)
        stopTimer();
}

} // namespace iconsequence
