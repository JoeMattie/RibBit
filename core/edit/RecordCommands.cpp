#include "core/edit/RecordCommands.h"

#include "core/edit/Refused.h"
#include "core/edit/SlotCommands.h"

#include <variant>

namespace iconsequence {

namespace {

bool isStop(const Slot& slot)
{
    return std::holds_alternative<Stop>(slot);
}

bool isBreak(const Slot& slot)
{
    return std::holds_alternative<PatternBreak>(slot);
}

bool isNote(const Slot& slot)
{
    return std::holds_alternative<Note>(slot);
}

bool isGlide(const Slot& slot)
{
    const auto* note = std::get_if<Note>(&slot);
    return note && note->glide;
}

/// A sound that comes to this slot does not go on past it.
bool endsSound(const Slot& slot)
{
    return isStop(slot) || (isNote(slot) && !isGlide(slot));
}

/// Enough to pass every step twice, whichever way the song plays.
int mostVisits(const Song& song)
{
    return 2 * stepCount * (static_cast<int>(song.order.size()) + 1);
}

} // namespace

Take::Take(Editor& songEditor, RecordOptions recordOptions)
    : editor(songEditor), options(recordOptions), songBefore(songEditor.snapshot())
{
    editor.beginTake("Live recording");
}

Take::~Take()
{
    editor.endTake();
}

Status Take::add(const std::vector<RecordedSlot>& recorded, PlayOptions playing)
{
    Status result = Done{};
    for (const RecordedSlot& each : recorded) {
        if (const auto* note = std::get_if<Note>(&each.slot)) {
            const Status status = press(each, *note, playing);
            if (result)
                result = status;
        } else if (!isStop(each.slot)) {
            reach(each);
        } else if (held && held->track == each.track) {
            letGo(each, playing);
        }
    }
    return result;
}

void Take::reach(const RecordedSlot& step)
{
    if (trackToWipe) {
        const Place place = placeOf(step.step, *trackToWipe);
        if (canBeWiped(place))
            static_cast<void>(write(place, Empty{}));
    }
    if (!held || placeOf(step.step, held->track) == placeOf(held->step, held->track))
        return;
    // Playback jumped before it came to the note, so this step is already one after it.
    if (step.visit <= held->visit)
        held->visit = step.visit - 1;
    if (endsSound(slotAt(editor.song(), placeOf(step.step, held->track))))
        held.reset();
}

Status Take::press(const RecordedSlot& key, Note note, PlayOptions playing)
{
    if (held && held->track != key.track)
        letGo(key, playing);
    trackToWipe = key.track;

    note.glide = false;
    const auto uselessStop = stopNeededOnlyBy(key, playing);
    if (const Status status = write(placeOf(key.step, key.track), note); !status) {
        letGo(key, playing);
        return status;
    }
    if (uselessStop)
        static_cast<void>(write(*uselessStop, Empty{}));
    held = HeldNote{key.step, key.track, key.visit};
    return Done{};
}

void Take::letGo(const RecordedSlot& nearest, PlayOptions playing)
{
    if (!held)
        return;
    const Song& song = editor.song();
    const auto from = nearest.visit > held->visit ? nearest.step : nextPosition(song, held->step, playing);
    const auto place = findAhead(song, held->track, from, playing,
        [&](const Place& here) { return !isGlide(slotAt(song, here)) || canBeWiped(here); });
    held.reset();
    if (place && (slotAt(song, *place) == Slot{Empty{}} || canBeWiped(*place)))
        static_cast<void>(write(*place, Stop{}));
}

Status Take::write(const Place& place, const Slot& slot)
{
    if (isBreak(slotAt(editor.song(), place)))
        return refused("The pattern ends before this step.");
    const Status status = editor.apply(setSlot(place.pattern, {place.track, place.step}, slot));
    if (status)
        written[place] = slot;
    return status;
}

/// The stop that the note in this slot runs into, if both are new and no other sound ends there.
std::optional<Take::Place> Take::stopNeededOnlyBy(const RecordedSlot& note, PlayOptions playing) const
{
    const Song& song = editor.song();
    const Place place = placeOf(note.step, note.track);
    if (!isNote(slotAt(song, place)) || isOld(place))
        return std::nullopt;
    const auto end = findAhead(song, note.track, nextPosition(song, note.step, playing), playing,
        [&](const Place& here) { return endsSound(slotAt(song, here)); });
    if (!end || !isStop(slotAt(song, *end)) || isOld(*end) || endsForOthers(*end, note, playing))
        return std::nullopt;
    return end;
}

/// Whether this stop also ends a sound that another slot started, anywhere in the song or in the loop
/// that plays now.
bool Take::endsForOthers(const Place& stop, const RecordedSlot& note, PlayOptions playing) const
{
    const Song& song = editor.song();
    const Place expected = placeOf(note.step, note.track);
    const auto findOther = [&](std::optional<PlayPosition> from, PlayOptions order) {
        std::optional<Place> started; // Where the sound that goes on now came from. Nothing in silence.
        return findAhead(song, note.track, from, order, [&](const Place& here) {
            const Slot& slot = slotAt(song, here);
            if (here == stop && started && started != expected)
                return true;
            if (isStop(slot))
                started.reset();
            else if (isNote(slot) && (!isGlide(slot) || !started))
                started = here;
            return false;
        });
    };
    const PlayOptions wholeSong{.loopPattern = false, .repeatSong = playing.repeatSong};
    return findOther(firstPlayable(song, startOfSong(song), wholeSong), wholeSong) || findOther(note.step, playing);
}

/// Whether the slot holds what it held before the take, and not because it was recorded again.
bool Take::isOld(const Place& place) const
{
    const Slot& now = slotAt(editor.song(), place);
    const auto recorded = written.find(place);
    return now == slotAt(*songBefore, place) && (recorded == written.end() || recorded->second != now);
}

bool Take::canBeWiped(const Place& place) const
{
    const Slot& slot = slotAt(editor.song(), place);
    return options.oldNotes == OldNotes::wipe && (isNote(slot) || isStop(slot)) && isOld(place);
}

const Slot& Take::slotAt(const Song& song, const Place& place)
{
    static const Slot nothing;
    const SlotPosition position{place.track, place.step};
    const Pattern* pattern = song.findPattern(place.pattern);
    return pattern && isInGrid(position) ? pattern->at(position) : nothing;
}

/// Follows a row in the order in which it plays, up to the first slot that is wanted.
template <typename IsWanted>
std::optional<Take::Place> Take::findAhead(
    const Song& song, int track, std::optional<PlayPosition> from, PlayOptions playing, IsWanted isWanted)
{
    for (int visits = mostVisits(song); from && visits > 0; --visits) {
        const Place place = placeOf(*from, track);
        if (isWanted(place))
            return place;
        from = nextPosition(song, *from, playing);
    }
    return std::nullopt;
}

} // namespace iconsequence
