// STUB: live recording is paused. This part, which writes into the grid, follows the new rules, but it has not
// been built or tested yet. The part in synth/engine that knows about time and sound is still missing.
#include "core/edit/Take.h"

#include "core/edit/ChangePattern.h"
#include "core/edit/SlotCommands.h"

#include <algorithm>
#include <utility>
#include <variant>

namespace iconsequence {

namespace {

/// Unlike a note that is typed on another one, a recorded note does not take over a tail.
Command writeAsNew(PatternId pattern, SlotPosition position, const Slot& slot)
{
    return editPattern("Live recording", pattern, [=](const Song&, PatternEdit& edit) -> Status {
        if (!isInGrid(position))
            return outsideGrid();
        edit.write(position, slot);
        return Done{};
    });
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

Status Take::reach(const PlayPosition& step, Arrival arrival)
{
    if (key && key->isInGrid && arrival == Arrival::jumpIntoMiddle)
        key.reset();
    if (key)
        key->isOnItsNote = false;
    current = step;
    wipe();
    Status result = Done{};
    for (int track = 0; track < trackCount; ++track)
        if (const Status status = writeWaiting(track); result)
            result = status;
    if (key && !key->isOnItsNote && std::holds_alternative<Note>(slotAt(placeOn(key->track))))
        key.reset(); // That note plays now. In a loop it can be the one of the key itself.
    return result;
}

void Take::passMiddle()
{
    if (key && key->isInGrid && !key->isOnItsNote && slotAt(placeOn(key->track)) == Slot{Empty{}})
        static_cast<void>(write(placeOn(key->track), Hold{}));
}

Status Take::press(int track, const Note& note, NearestStep nearest)
{
    letGo();
    const PatternId anyPattern = editor.song().patterns.front().id;
    if (const Status status = editor.check(setSlot(anyPattern, {track, 0}, note)); !status)
        return status;

    chooseTrackToWipe(track);
    key = Key{.track = track};
    waiting.at(track) = note;
    waiting.at(track)->glide = false;
    return nearest == NearestStep::current ? writeWaiting(track) : Done{};
}

Take::SoundGoesOn Take::letGo()
{
    const auto released = std::exchange(key, std::nullopt);
    const bool stepHoldsIt = released
        && (!released->isInGrid || released->isOnItsNote || slotAt(placeOn(released->track)) == Slot{Hold{}});
    return stepHoldsIt ? SoundGoesOn::withGrid : SoundGoesOn::no;
}

std::optional<int> Take::heldTrack() const
{
    return key ? std::optional(key->track) : std::nullopt;
}

bool Take::isWaiting() const
{
    return std::ranges::any_of(waiting, [](const auto& note) { return note.has_value(); });
}

void Take::close()
{
    letGo();
    trackToWipe.reset();
}

Status Take::closeAfterStop(const std::optional<PlayPosition>& wouldComeNext)
{
    close();
    if (wouldComeNext)
        return reach(*wouldComeNext);
    waiting.fill(std::nullopt);
    return Done{};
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
            if (isToBeWiped({pattern.id, *trackToWipe, step}))
                pattern.at({*trackToWipe, step}) = Empty{};
    return song;
}

void Take::wipe()
{
    if (trackToWipe && isToBeWiped(placeOn(*trackToWipe)))
        static_cast<void>(write(placeOn(*trackToWipe), Empty{}));
}

/// Writes the note that waits on this track, if there is one, on the step that plays now.
Status Take::writeWaiting(int track)
{
    const auto note = std::exchange(waiting.at(track), std::nullopt);
    if (!note)
        return Done{};
    const Status status = write(placeOn(track), *note);
    const bool isOfKey = key && key->track == track;
    if (isOfKey && status)
        key = Key{.track = track, .isInGrid = true, .isOnItsNote = true};
    else if (isOfKey)
        key.reset();
    return status;
}

Status Take::write(const Place& place, const Slot& slot)
{
    // Noted first, because Editor::onChange may ask for songToHear().
    const auto earlier = written.find(place);
    const auto noted = earlier == written.end() ? std::nullopt : std::optional(earlier->second);
    written[place] = slot;
    const Status status = editor.apply(writeAsNew(place.pattern, {place.track, place.step}, slot));
    if (!status && noted)
        written[place] = *noted;
    else if (!status)
        written.erase(place);
    return status;
}

/// Whether the slot holds what it held before the take, and not because it was recorded again.
bool Take::isOld(const Place& place) const
{
    const Pattern* now = editor.song().findPattern(place.pattern);
    const Pattern* before = songBefore->findPattern(place.pattern);
    if (!now || !before || now->identity != before->identity)
        return false;
    const SlotPosition position{place.track, place.step};
    const auto recorded = written.find(place);
    return now->at(position) == before->at(position)
        && (recorded == written.end() || recorded->second != now->at(position));
}

bool Take::isToBeWiped(const Place& place) const
{
    const Slot& slot = slotAt(place);
    const bool sounds = std::holds_alternative<Note>(slot) || std::holds_alternative<Hold>(slot);
    return options.oldNotes == OldNotes::wipe && sounds && isOld(place);
}

const Slot& Take::slotAt(const Place& place) const
{
    static const Slot nothing;
    const SlotPosition position{place.track, place.step};
    const Pattern* pattern = editor.song().findPattern(place.pattern);
    return pattern && isInGrid(position) ? pattern->at(position) : nothing;
}

} // namespace iconsequence
