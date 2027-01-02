#include "core/edit/Take.h"

#include "core/edit/OwnStop.h"
#include "core/edit/SlotCommands.h"
#include "core/playback/SongNames.h"

#include <algorithm>
#include <utility>
#include <variant>

namespace iconsequence {

namespace {

/// At the highest tempo, these take more than three seconds. No sound and no key comes later than that.
constexpr std::size_t mostVisitsKept = 64;

bool isEmpty(const Slot& slot)
{
    return std::holds_alternative<Empty>(slot);
}

bool isGlide(const Slot& slot)
{
    const auto* note = std::get_if<Note>(&slot);
    return note && note->glide;
}

/// Whether both are to the same step of the same column.
bool goToSameStep(const StepVisit& one, const StepVisit& other)
{
    return one.column == other.column && one.step == other.step;
}

} // namespace

Take::Take(const Editor& songEditor, Write write, Options playOptions)
    : editor(songEditor),
      writeToSong(std::move(write)),
      options(std::move(playOptions)),
      songBefore(songEditor.snapshot())
{
}

void Take::reach(const StepVisit& visit)
{
    if (visit.number <= newestVisit())
        return;
    visits.push_back(visit);
    if (visits.size() > mostVisitsKept)
        visits.pop_front();
    for (int track = 0; track < trackCount; ++track) {
        wipe(track, visit);
        follow(track, visit);
    }
}

void Take::setWiping(bool shouldWipe)
{
    isWiping = shouldWipe;
}

void Take::wipeOn(std::vector<int> tracks)
{
    wipedTracks = std::move(tracks);
}

bool Take::isWipedOn(int track) const
{
    return isWiping && std::ranges::count(wipedTracks, track) > 0;
}

void Take::wipe(int track, const StepVisit& visit)
{
    if (isWipedOn(track) && isOld(track, visit))
        write(track, visit, Empty{});
}

/// Whether a note or stop stands there that was in the song before the take.
bool Take::isOld(int track, const StepVisit& visit) const
{
    const auto place = placeOf(track, visit);
    if (!place || !canTakeNote(track, visit) || holds(newNotes, track, visit) || holds(newStops, track, visit))
        return false;
    const Slot& slot = *slotAt(track, visit);
    const auto before = std::ranges::find(songBefore->patterns, place->pattern, &Pattern::identity);
    return !isEmpty(slot) && before != songBefore->patterns.end() && before->at(place->slot) == slot;
}

Take::Silence Take::silenceAfter(const StepVisit& visit, const std::vector<int>& moreTracks) const
{
    const auto next = isWiping ? nextAfter(visit) : std::nullopt;
    if (!next)
        return {};
    Silence silence{.visit = next->number};
    for (int track = 0; track < trackCount; ++track)
        if ((isWipedOn(track) || std::ranges::count(moreTracks, track) > 0) && isOld(track, *next))
            silence.tracks.push_back(track);
    return silence;
}

/// What this visit means for the key on this track, if there is one.
void Take::follow(int track, const StepVisit& visit)
{
    auto& key = keyOn(track);
    if (!key)
        return;
    if (!key->writtenAt) {
        if (visit.number < key->from)
            return;
        const bool isWritten = visit.number == key->from && canTakeNote(track, visit) && writeNote(track, visit);
        if (!isWritten || (key->until && key->getsNoStop))
            key.reset();
        return;
    }
    if (visit.number <= key->from)
        return;
    const Slot* slot = slotAt(track, visit);
    const bool isDue = key->until && visit.number >= *key->until;
    if (!isDue) {
        const bool endsNote = slot && !isEmpty(*slot) && !isGlide(*slot);
        if (endsNote && !key->endedBy)
            key->endedBy = visit.number;
        return;
    }
    const bool goesOn = slot && !key->endedBy;
    const auto isThisStep = [&](const StepVisit& glide) { return goToSameStep(glide, visit); };
    if (goesOn && isGlide(*slot) && std::ranges::none_of(key->glides, isThisStep)) {
        key->glides.push_back(visit);
        key->until = visit.number + 1; // The stop has to come after the glide, which would go on sounding.
        return;
    }
    const bool isNeeded = goesOn && isEmpty(*slot) && hasNote(track, *key->writtenAt); // Somebody may have erased it.
    if (isNeeded && write(track, visit, Stop{}))
        remember(newStops, track, visit);
    key.reset();
}

bool Take::press(int track, const Note& note, std::uint32_t visit)
{
    const StepVisit* now = begun(visit);
    if (now ? !canTakeNote(track, *now) : visit <= newestVisit())
        return false;

    auto& key = keyOn(track);
    const auto before = std::exchange(
        key, Key{.note = note, .from = visit, .getsNoStop = direction == PlayDirection::backwards});
    key->note.glide = false;
    if (!now)
        return true;
    if (!writeNote(track, *now)) {
        key = before;
        return false;
    }
    for (const StepVisit& later : visits) {
        if (later.number > visit)
            wipe(track, later);
        follow(track, later);
    }
    return true;
}

std::uint32_t Take::release(int track, std::uint32_t visit)
{
    auto& key = keyOn(track);
    if (!key || key->until)
        return visit;
    const std::uint32_t end = std::max(visit, key->from + 1);
    const bool hasEnded = key->endedBy && *key->endedBy <= end;
    if (hasEnded || (key->getsNoStop && key->writtenAt)) {
        key.reset();
        return end;
    }
    key->endedBy.reset(); // Something the ears have not come to yet.
    key->until = end;
    for (const StepVisit& later : visits)
        if (later.number >= end)
            follow(track, later);
    return key ? *key->until : end;
}

void Take::jump()
{
    for (auto& key : keys)
        if (key)
            key->glides.clear();
}

void Take::turn(PlayDirection wanted)
{
    if (direction == wanted)
        return;
    const auto next = visits.empty() ? std::nullopt : nextAfter(visits.back());
    direction = wanted;
    for (int track = 0; track < trackCount; ++track) {
        auto& key = keyOn(track);
        const auto waitsForStop = [&key] { return key && key->writtenAt && key->until; };
        if (waitsForStop() && next)
            follow(track, *next);
        if (waitsForStop())
            key.reset();
        if (key)
            key->getsNoStop = true;
    }
}

bool Take::isWaiting() const
{
    return std::ranges::any_of(keys, [](const auto& key) { return key && key->until; });
}

void Take::finishInSilence()
{
    while (isWaiting()) {
        const auto next = visits.empty() ? std::nullopt : nextAfter(visits.back());
        if (!next)
            break;
        reach(*next);
    }
    keys.fill(std::nullopt);
}

/// Where the song goes on from there. Empty when nothing can play.
std::optional<StepVisit> Take::nextAfter(const StepVisit& visit) const
{
    const Song& song = editor.song();
    const auto now = positionOf(visit);
    const auto next = now ? nextStep(song, *now, options(), direction) : std::nullopt;
    return next ? std::optional(StepVisit{visit.number + 1, namePlace(song, *next->place), next->step}) : std::nullopt;
}

/// Null when the visit has not begun yet, and when that is too long ago.
const StepVisit* Take::begun(std::uint32_t visit) const
{
    const auto found = std::ranges::find(visits, visit, &StepVisit::number);
    return found == visits.end() ? nullptr : &*found;
}

/// Empty when the song does not have the column any more.
std::optional<PlayPosition> Take::positionOf(const StepVisit& visit) const
{
    const auto place = visit.column ? findPlace(editor.song().order, *visit.column) : std::nullopt;
    return place ? std::optional(PlayPosition{place, visit.step}) : std::nullopt;
}

/// Null when the song does not have the column any more.
const Slot* Take::slotAt(int track, const StepVisit& visit) const
{
    const Song& song = editor.song();
    const auto at = positionOf(visit);
    return at ? &iconsequence::slotAt(song, song.order.at(static_cast<std::size_t>(*at->place)), {track, at->step})
              : nullptr;
}

/// Empty when no pattern stands there.
std::optional<Take::Place> Take::placeOf(int track, const StepVisit& visit) const
{
    const Song& song = editor.song();
    const auto at = positionOf(visit);
    const auto id = at ? song.order.at(static_cast<std::size_t>(*at->place)).at(rowOf(track)) : std::nullopt;
    const Pattern* pattern = id ? song.findPattern(*id) : nullptr;
    return pattern ? std::optional(Place{pattern->identity, inPattern({track, visit.step})}) : std::nullopt;
}

bool Take::hasNote(int track, const StepVisit& visit) const
{
    const Slot* slot = slotAt(track, visit);
    return slot && std::holds_alternative<Note>(*slot);
}

bool Take::canTakeNote(int track, const StepVisit& visit) const
{
    const Slot* slot = slotAt(track, visit);
    return slot && !std::holds_alternative<PatternBreak>(*slot);
}

/// The stop that the take has written for the note here, when no other note needs it.
std::optional<StepVisit> Take::newStopOf(int track, const StepVisit& note) const
{
    if (!hasNote(track, note) || !holds(newNotes, track, note))
        return std::nullopt;
    const Song& song = editor.song();
    const auto stop = ownStopOf(song, track, positionOf(note).value(), options());
    if (!stop)
        return std::nullopt;
    const StepVisit there{.column = namePlace(song, *stop->place), .step = stop->step};
    return holds(newStops, track, there) ? std::optional(there) : std::nullopt;
}

/// A new note on one of the same take also removes the stop of that one, which would cut it short.
bool Take::writeNote(int track, const StepVisit& visit)
{
    auto& key = keyOn(track);
    const auto stopBefore = newStopOf(track, visit);
    if (!write(track, visit, key->note))
        return false;
    key->writtenAt = visit;
    remember(newNotes, track, visit);
    if (stopBefore)
        write(track, *stopBefore, Empty{});
    return true;
}

bool Take::write(int track, const StepVisit& visit, const Slot& slot)
{
    const auto at = positionOf(visit);
    return at && writeToSong(setSlot(*at->place, {track, at->step}, slot));
}

void Take::remember(std::vector<Place>& places, int track, const StepVisit& visit) const
{
    if (!holds(places, track, visit))
        places.push_back(placeOf(track, visit).value());
}

bool Take::holds(const std::vector<Place>& places, int track, const StepVisit& visit) const
{
    const auto place = placeOf(track, visit);
    return place && std::ranges::count(places, *place) > 0;
}

} // namespace iconsequence
