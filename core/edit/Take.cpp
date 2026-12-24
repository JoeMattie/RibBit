// STUB: live recording is on hold, because the rules for how a note ends may change. Take has no tests yet,
// treats the end of a take by an older draft of the rules, and nothing in synth/engine uses it so far.
#include "core/edit/Take.h"

#include "core/edit/Refused.h"
#include "core/edit/SlotCommands.h"

#include <algorithm>
#include <cstddef>
#include <utility>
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

constexpr std::size_t mostVisitsKept = 64; // More than a second, at the fastest tempo.

/// Enough to pass every step twice, whichever way the song plays.
int enoughSteps(const Song& song)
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

Status Take::reach(const Visit& visit, PlayOptions playing)
{
    playOptions = playing;
    visits.push_back(visit);
    if (visits.size() > mostVisitsKept)
        visits.pop_front();
    wipe(visit);
    return catchUp();
}

Status Take::press(int track, const Note& note, std::int64_t visit)
{
    const PatternId anyPattern = editor.song().patterns.front().id;
    if (const Status status = editor.check(setSlot(anyPattern, {track, 0}, note)); !status) {
        letGo(visit);
        return status;
    }
    std::erase_if(keys, [&](const Key& key) { return key.track == track; });
    keys.push_back({.track = track, .note = note, .visit = visit, .seenUntil = visit - 1});
    keys.back().note.glide = false;

    chooseTrackToWipe(track);
    for (const Visit& later : visits)
        if (later.number > visit)
            wipe(later);
    return catchUp();
}

void Take::letGo(std::int64_t visit)
{
    if (!heldTrack())
        return;
    Key& key = keys.back();
    key.stopFrom = std::max(visit, key.visit + 1);
    // Visits that were reported before the key can hold its stop after all.
    if (key.seenUntil >= *key.stopFrom) {
        key.seenUntil = *key.stopFrom - 1;
        key.hasEnded = false;
    }
    static_cast<void>(catchUp());
}

Status Take::finish(std::optional<PlayPosition> next, PlayOptions playing)
{
    playOptions = playing;
    trackToWipe.reset();
    Status result = Done{};
    std::int64_t number = visits.empty() ? 0 : visits.back().number;
    for (int steps = enoughSteps(editor.song()); next && !keys.empty() && steps > 0; --steps) {
        const Status status = reach({*next, ++number}, playing);
        if (result)
            result = status;
        next = nextPosition(editor.song(), *next, playing);
    }
    return result;
}

std::optional<int> Take::heldTrack() const
{
    return keys.empty() || keys.back().stopFrom ? std::nullopt : std::optional{keys.back().track};
}

/// Lets every key look at the visits that it has not seen yet.
Status Take::catchUp()
{
    Status result = Done{};
    for (Key& key : keys) {
        for (const Visit& visit : visits) {
            if (visit.number <= key.seenUntil || key.hasEnded)
                continue;
            key.seenUntil = visit.number;
            const Status status = look(key, visit);
            if (result)
                result = status;
        }
    }
    std::erase_if(keys, [](const Key& key) { return key.hasEnded && key.stopFrom; });
    return result;
}

Status Take::look(Key& key, const Visit& visit)
{
    if (visit.number == key.visit)
        return writeNote(key, visit.step);
    if (visit.number > key.visit)
        lookForEnd(key, visit);
    return Done{};
}

Status Take::writeNote(Key& key, const PlayPosition& step)
{
    const Place place = placeOf(step, key.track);
    const auto uselessStop = stopNeededOnlyBy(place, step);
    const Status status = write(place, key.note);
    if (status && uselessStop)
        static_cast<void>(write(*uselessStop, Empty{}));
    key.place = place;
    key.hasEnded = !status;
    return status;
}

/// Finds out whether the note ends at this visit, and writes a stop if the note needs one there.
void Take::lookForEnd(Key& key, const Visit& visit)
{
    const Place place = placeOf(visit.step, key.track);
    const Slot& slot = slotAt(editor.song(), place);
    const bool canStop = key.stopFrom && visit.number >= *key.stopFrom;
    if (canStop && (slot == Slot{Empty{}} || canBeWiped(place))) {
        static_cast<void>(write(place, Stop{}));
        key.hasEnded = true;
    } else if (endsSound(slot)) {
        // A key that is held also holds its own note when that comes round again.
        key.hasEnded = canStop || place != key.place;
    } else if (canStop) {
        key.hasEnded = key.firstGlide == place;
        key.firstGlide = key.firstGlide.value_or(place);
    }
}

void Take::wipe(const Visit& visit)
{
    if (trackToWipe && canBeWiped(placeOf(visit.step, *trackToWipe)))
        static_cast<void>(write(placeOf(visit.step, *trackToWipe), Empty{}));
}

bool Take::setOptions(RecordOptions newOptions)
{
    const OldNotes before = std::exchange(options, newOptions).oldNotes;
    return trackToWipe && before != options.oldNotes;
}

bool Take::chooseTrackToWipe(int track)
{
    const auto before = std::exchange(trackToWipe, track);
    return before != trackToWipe && options.oldNotes == OldNotes::wipe;
}

std::shared_ptr<const Song> Take::songToHear() const
{
    if (!trackToWipe || options.oldNotes == OldNotes::keep)
        return editor.snapshot();
    auto song = std::make_shared<Song>(editor.song());
    for (Pattern& pattern : song->patterns)
        for (int step = 0; step < stepCount; ++step)
            if (canBeWiped({pattern.id, *trackToWipe, step}))
                pattern.at({*trackToWipe, step}) = Empty{};
    return song;
}

Status Take::write(const Place& place, const Slot& slot)
{
    if (isBreak(slotAt(editor.song(), place)))
        return refused("The pattern ends before this step.");
    // Noted first, because Editor::onChange may ask for songToHear().
    const auto earlier = written.find(place);
    const Slot noted = earlier == written.end() ? Slot{Empty{}} : earlier->second;
    written[place] = slot;
    const Status status = editor.apply(setSlot(place.pattern, {place.track, place.step}, slot));
    if (!status)
        written[place] = noted;
    return status;
}

/// The stop that the note in this slot runs into, if both are new and no other sound ends there.
std::optional<Take::Place> Take::stopNeededOnlyBy(const Place& note, const PlayPosition& step) const
{
    const Song& song = editor.song();
    if (!isNote(slotAt(song, note)) || isOld(note))
        return std::nullopt;
    const auto end = findAhead(song, note.track, nextPosition(song, step, playOptions), playOptions,
        [&](const Place& place) { return endsSound(slotAt(song, place)); });
    if (!end || !isStop(slotAt(song, *end)) || isOld(*end) || endsForOthers(*end, note, step))
        return std::nullopt;
    return end;
}

/// Whether this stop also ends a sound that another slot started, anywhere in the song or in what
/// plays from this step on.
bool Take::endsForOthers(const Place& stop, const Place& note, const PlayPosition& step) const
{
    const Song& song = editor.song();
    const auto findOther = [&](std::optional<PlayPosition> from, PlayOptions order) {
        std::optional<Place> started; // The slot that started what sounds now. Nothing in silence.
        return findAhead(song, note.track, from, order, [&](const Place& place) {
            const Slot& slot = slotAt(song, place);
            if (place == stop && started && started != note)
                return true;
            if (isStop(slot))
                started.reset();
            else if (isNote(slot) && (!isGlide(slot) || !started))
                started = place;
            return false;
        }).has_value();
    };
    PlayOptions wholeSong = playOptions;
    wholeSong.loopPattern = false;
    return findOther(firstPlayable(song, startOfSong(song), wholeSong), wholeSong) || findOther(step, playOptions);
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
    for (int steps = enoughSteps(song); from && steps > 0; --steps) {
        const Place place = placeOf(*from, track);
        if (isWanted(place))
            return place;
        from = nextPosition(song, *from, playing);
    }
    return std::nullopt;
}

} // namespace iconsequence
