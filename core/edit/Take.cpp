#include "core/edit/Take.h"

#include "core/edit/SlotCommands.h"
#include "core/playback/SongNames.h"

#include <algorithm>
#include <utility>
#include <variant>

namespace iconsequence {

namespace {

/// At the highest tempo, these take more than three seconds. No sound and no key comes later than that.
constexpr std::size_t mostVisitsKept = 64;

} // namespace

Take::Take(const Editor& songEditor, Write write) : editor(songEditor), writeToSong(std::move(write)) {}

void Take::reach(const StepVisit& visit)
{
    if (visit.number <= newestVisit())
        return;
    visits.push_back(visit);
    if (visits.size() > mostVisitsKept)
        visits.pop_front();
    for (int track = 0; track < trackCount; ++track)
        follow(track, visit);
}

/// What this visit means for the key on this track, if there is one.
void Take::follow(int track, const StepVisit& visit)
{
    auto& key = keys.at(static_cast<std::size_t>(track));
    if (!key)
        return;
    if (!key->written) {
        if (visit.number != key->from || !writeNote(track, visit))
            key.reset();
        return;
    }
    if (visit.number <= key->from || key->endedBy)
        return;
    if (!isEmpty(track, visit))
        key->endedBy = visit.number;
    else if (key->until == visit.number)
        write(track, visit, Stop{});
    if (key->until && (key->endedBy || key->until == visit.number))
        key.reset();
}

bool Take::press(int track, const Note& note, std::uint32_t visit)
{
    const auto* held = keyDown();
    auto& key = keys.at(static_cast<std::size_t>(track));
    if (held && held != &key)
        return false;
    const StepVisit* now = begun(visit);
    if (now ? !canTakeNote(track, *now) : visit <= newestVisit())
        return false;

    const auto before = std::exchange(key, Key{.note = note, .from = visit});
    key->note.glide = false;
    if (!now)
        return true;
    if (!writeNote(track, *now)) {
        key = before;
        return false;
    }
    for (const StepVisit& later : visits)
        follow(track, later);
    return true;
}

std::uint32_t Take::release(std::uint32_t visit)
{
    auto* key = keyDown();
    if (!key)
        return visit;
    const std::uint32_t end = std::max(visit, (*key)->from + 1);
    const bool hasEnded = (*key)->endedBy && *(*key)->endedBy <= end;
    if (!hasEnded && end > newestVisit()) {
        (*key)->until = end;
        return end;
    }
    if (const StepVisit* now = begun(end); now && !hasEnded)
        write(static_cast<int>(key - keys.data()), *now, Stop{});
    key->reset();
    return end;
}

void Take::dropKeys()
{
    keys.fill(std::nullopt);
}

std::optional<Take::Key>* Take::keyDown()
{
    const auto down = std::ranges::find_if(keys, [](const auto& key) { return key && !key->until; });
    return down == keys.end() ? nullptr : &*down;
}

/// Null when the visit has not begun yet, and when that is too long ago.
const StepVisit* Take::begun(std::uint32_t visit) const
{
    const auto found = std::ranges::find(visits, visit, &StepVisit::number);
    return found == visits.end() ? nullptr : &*found;
}

/// Null when the song does not have the column any more.
const Slot* Take::slotAt(int track, const StepVisit& visit) const
{
    const Song& song = editor.song();
    const auto place = visit.column ? findPlace(song.order, *visit.column) : std::nullopt;
    if (!place)
        return nullptr;
    return &iconsequence::slotAt(song, song.order[static_cast<std::size_t>(*place)], {track, visit.step});
}

/// Empty when no pattern stands there.
std::optional<Take::Place> Take::placeOf(int track, const StepVisit& visit) const
{
    const Song& song = editor.song();
    const auto place = visit.column ? findPlace(song.order, *visit.column) : std::nullopt;
    const auto id = place ? song.order[static_cast<std::size_t>(*place)].at(rowOf(track)) : std::nullopt;
    const Pattern* pattern = id ? song.findPattern(*id) : nullptr;
    return pattern ? std::optional(Place{pattern->identity, inPattern({track, visit.step})}) : std::nullopt;
}

bool Take::isEmpty(int track, const StepVisit& visit) const
{
    const Slot* slot = slotAt(track, visit);
    return slot && std::holds_alternative<Empty>(*slot);
}

bool Take::canTakeNote(int track, const StepVisit& visit) const
{
    const Slot* slot = slotAt(track, visit);
    if (!slot || std::holds_alternative<PatternBreak>(*slot))
        return false;
    const auto place = placeOf(track, visit);
    const bool isNew = std::holds_alternative<Note>(*slot) && place && std::ranges::count(newNotes, *place) > 0;
    const auto& key = keys.at(static_cast<std::size_t>(track));
    return !isNew || (key && key->written == place);
}

bool Take::writeNote(int track, const StepVisit& visit)
{
    auto& key = keys.at(static_cast<std::size_t>(track));
    if (!canTakeNote(track, visit) || !write(track, visit, key->note))
        return false;
    key->written = placeOf(track, visit);
    newNotes.push_back(*key->written);
    return true;
}

bool Take::write(int track, const StepVisit& visit, const Slot& slot)
{
    const auto place = visit.column ? findPlace(editor.song().order, *visit.column) : std::nullopt;
    return place && writeToSong(setSlot(*place, {track, visit.step}, slot));
}

} // namespace iconsequence
