#include "Workspace.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {

bool isSamePlace(const PlayPosition& a, const PlayPosition& b)
{
    return a.pattern == b.pattern && a.orderIndex == b.orderIndex;
}

std::optional<int> firstPlaceInOrder(const Song& song, PatternId pattern)
{
    const auto found = std::ranges::find(song.order, pattern);
    if (found == song.order.end())
        return std::nullopt;
    return static_cast<int>(std::distance(song.order.begin(), found));
}

/// What to show after an edit. A place in the order stays the same place, so when its pattern is
/// removed the next one moves up into view, or the one before it at the end of the song.
PlayPosition stillShown(const Song& song, const PlayPosition& shown)
{
    if (!shown.orderIndex)
        return song.findPattern(shown.pattern) ? shown : startOfSong(song);
    const int place = std::clamp(*shown.orderIndex, 0, static_cast<int>(song.order.size()) - 1);
    return {song.order.at(static_cast<std::size_t>(place)), place, 0};
}

} // namespace

Workspace::Workspace(Editor& editorToUse, LiveEngine& engineToUse, const HeardPlayhead& heardToUse,
                     juce::ChangeBroadcaster& heardChangesToFollow, juce::ChangeBroadcaster& songChangesToFollow,
                     const Toggles& togglesToUse)
    : editor(editorToUse),
      engine(engineToUse),
      heard(heardToUse),
      heardChanges(heardChangesToFollow),
      songChanges(songChangesToFollow),
      toggles(togglesToUse),
      shown(startOfSong(editor.song())),
      waitingPlayhead(shown),
      toldPlayhead(shown)
{
    heardChanges.addChangeListener(this);
    songChanges.addChangeListener(this);
}

Workspace::~Workspace()
{
    songChanges.removeChangeListener(this);
    heardChanges.removeChangeListener(this);
}

const Pattern& Workspace::shownPattern() const
{
    return *editor.song().findPattern(shownPatternId());
}

void Workspace::showPattern(PatternId pattern, std::optional<int> orderIndex)
{
    const PlayPosition wanted{pattern, orderIndex, 0};
    if (shownNow() == wanted || !editor.song().findPattern(pattern))
        return;
    shown = wanted;
    listeners.call([](Listener& listener) { listener.shownPatternChanged(); });
}

Status Workspace::openSong(Song song)
{
    if (Status opened = editor.open(std::move(song)); !opened)
        return opened;
    stopPlaying();
    currentInstrument = InstrumentNumber{1};
    placeCursor({}, SlotRect::single({}));
    backToStart();
    return Done{};
}

void Workspace::tapSlot(SlotPosition position)
{
    const SlotRect slot = SlotRect::single(position);
    placeCursor({slot.track, slot.step}, slot);
    showVelocityOfNoteAtCursor();
    hearSlot(position);
    if (toggles.isOn(Toggle::tapMovesPlayhead))
        movePlayheadTo(cursorPosition.step);
}

void Workspace::select(const SlotRect& rect)
{
    if (!isInGrid(rect))
        return;
    placeCursor({rect.track, rect.step}, rect);
    showVelocityOfNoteAtCursor();
}

void Workspace::selectTrack()
{
    placeCursor(cursorPosition, SlotRect::wholeTrack(cursorPosition.track));
}

void Workspace::selectAll()
{
    placeCursor(cursorPosition, SlotRect::wholePattern());
}

void Workspace::step(int steps)
{
    moveCursorBy(steps);
    if (toggles.isOn(Toggle::hearStep) && !playing)
        engine.soundStep(shownPatternId(), cursorPosition.step);
}

void Workspace::pressStep(int steps)
{
    moveCursorBy(steps);
    if (toggles.isOn(Toggle::hearStep))
        holdNotes({.track = 0, .step = cursorPosition.step, .tracks = trackCount, .steps = 1});
}

void Workspace::hearSlot(SlotPosition position)
{
    if (toggles.isOn(Toggle::hearTappedNote))
        holdNotes(SlotRect::single(position));
}

void Workspace::setDragAction(DragAction action)
{
    if (std::exchange(chosenDragAction, action) != action)
        tellModeChanged();
}

void Workspace::setDragging(bool isDragging)
{
    dragging = isDragging;
    if (!dragging)
        letGoOfNotes();
    followPlayback();
}

void Workspace::dropSelection(SlotDistance wanted, DragAction action)
{
    const SlotDistance distance = limitToGrid(selectedSlots, wanted);
    if (distance == SlotDistance{})
        return;
    const PatternId pattern = shownPatternId();
    const SlotPosition target{selectedSlots.track + distance.tracks, selectedSlots.step + distance.steps};
    const Command drop =
        action == DragAction::move
            ? moveSlots(pattern, selectedSlots, distance)
            : pasteSlots(pattern, target, copySlots(shownPattern(), selectedSlots), {.gaps = Gaps::keep});
    if (apply(drop))
        shiftSelection(distance);
}

void Workspace::setWriting(bool shouldWrite)
{
    if (std::exchange(writing, shouldWrite) != shouldWrite)
        tellModeChanged();
}

Note Workspace::nextNote(Pitch pitch) const
{
    return {.pitch = pitch, .instrument = currentInstrument, .velocity = nextVelocity, .glide = false};
}

void Workspace::enterNote(Pitch pitch)
{
    if (apply(setSlot(shownPatternId(), cursorPosition, nextNote(pitch))))
        moveCursorAfterEntry();
}

void Workspace::enterStop()
{
    if (apply(setSlot(shownPatternId(), cursorPosition, Stop{})))
        moveCursorAfterEntry();
}

void Workspace::enterBreak()
{
    apply(setSlot(shownPatternId(), cursorPosition, PatternBreak{}));
}

std::optional<Note> Workspace::noteAtCursor() const
{
    const auto* note = std::get_if<Note>(&shownPattern().at(cursorPosition));
    return note ? std::optional(*note) : std::nullopt;
}

void Workspace::setVelocity(Velocity velocity)
{
    const bool wholeSelection = toggles.isOn(Toggle::velocityChangesSelection);
    nextVelocity = velocity;
    apply(iconsequence::setVelocity(shownPatternId(), wholeSelection ? selectedSlots : SlotRect::single(cursorPosition),
                                    velocity));
    tellModeChanged();
}

void Workspace::setGlideAtCursor(bool shouldGlide)
{
    apply(setGlide(shownPatternId(), SlotRect::single(cursorPosition), shouldGlide));
}

void Workspace::setInstrument(InstrumentNumber instrument)
{
    if (std::exchange(currentInstrument, instrument) != instrument)
        tellModeChanged();
}

void Workspace::clear()
{
    apply(clearSlots(shownPatternId(), selectedSlots));
}

void Workspace::cut()
{
    copy();
    apply(cutSlots(shownPatternId(), selectedSlots));
}

void Workspace::copy()
{
    clipboard = copySlots(shownPattern(), selectedSlots);
    tellModeChanged();
}

void Workspace::paste()
{
    if (!clipboard)
        return;
    const Gaps gaps = toggles.isOn(Toggle::pastedGapsErase) ? Gaps::erase : Gaps::keep;
    if (!apply(pasteSlots(shownPatternId(), cursorPosition, *clipboard, {.gaps = gaps})))
        return;
    const SlotPosition next = stepCursor(cursorPosition, clipboard->steps);
    placeCursor(next, SlotRect::single(next));
}

void Workspace::transpose(int semitones)
{
    apply(transposeSlots(shownPatternId(), selectedSlots, semitones));
}

void Workspace::rotate(int steps)
{
    apply(rotateSlots(shownPatternId(), selectedSlots, steps));
}

void Workspace::undo()
{
    showWhatChanged(editor.undo());
}

void Workspace::redo()
{
    showWhatChanged(editor.redo());
}

void Workspace::togglePlay()
{
    if (playing)
        stopPlaying();
    else
        startPlaying();
}

void Workspace::backToStart()
{
    const PlayPosition start = startOfSong(editor.song());
    if (playing && !engine.play(start))
        return;
    waitingPlayhead = start;
    showPattern(start.pattern, start.orderIndex);
    followPlayback();
}

void Workspace::setLooping(bool shouldLoop)
{
    if (playOptions.loopPattern == shouldLoop)
        return;
    playOptions.loopPattern = shouldLoop;
    engine.setOptions(playOptions);
    tellModeChanged();
}

PlayPosition Workspace::playhead() const
{
    const Playhead& now = heard.heard();
    return playing && now.state == PlayState::playing ? now.position : waitingPlayhead;
}

bool Workspace::isPlayheadShown() const
{
    return isSamePlace(playhead(), shownNow());
}

bool Workspace::apply(const Command& command)
{
    const Status status = editor.apply(command);
    if (!status) {
        const juce::String message = juce::String::fromUTF8(status.error().message.c_str());
        listeners.call([&](Listener& listener) { listener.messageToShow(message); });
    }
    return status.ok();
}

void Workspace::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &songChanges)
        followSong();
    else
        followPlayback();
}

void Workspace::followSong()
{
    const PlayPosition now = shownNow();
    if (std::exchange(shown, now) != now)
        listeners.call([](Listener& listener) { listener.shownPatternChanged(); });
}

void Workspace::followPlayback()
{
    const Playhead now = heard.heard();
    const bool isHeard = now.state == PlayState::playing;

    // An accepted Play that the engine has yet to carry out must not look like the end.
    const bool hasEnded = playing && !isHeard && engine.settled() && engine.playhead().state != PlayState::playing;
    if (hasEnded) {
        playing = false;
        waitingPlayhead = now.position;
    }

    // Only when playback enters a pattern, so that another one can be looked at in the meantime.
    const bool entersPattern = !followedPlace || !isSamePlace(*followedPlace, now.position);
    if (playing && isHeard && !dragging && entersPattern) {
        followedPlace = now.position;
        showPattern(now.position.pattern, now.position.orderIndex);
    }

    if (std::exchange(toldPlaying, playing) != playing)
        tellModeChanged();
    const PlayPosition position = playhead();
    if (std::exchange(toldPlayhead, position) != position)
        listeners.call([](Listener& listener) { listener.playheadMoved(); });
    if (hasEnded && now.state == PlayState::nothingToPlay)
        sayNothingToPlay();
}

PlayPosition Workspace::shownNow() const
{
    return stillShown(editor.song(), shown);
}

void Workspace::placeCursor(SlotPosition position, const SlotRect& newSelection)
{
    if (cursorPosition == position && selectedSlots == newSelection)
        return;
    cursorPosition = position;
    selectedSlots = newSelection;
    listeners.call([](Listener& listener) { listener.selectionChanged(); });
}

void Workspace::moveCursorAfterEntry()
{
    if (!toggles.isOn(Toggle::moveCursorAfterNote))
        return;
    const SlotPosition next = stepCursor(cursorPosition, 1);
    placeCursor(next, SlotRect::single(next));
}

void Workspace::moveCursorBy(int steps)
{
    const SlotPosition next = stepCursor(cursorPosition, steps);
    placeCursor(next, SlotRect::single(next));
    showVelocityOfNoteAtCursor();
}

void Workspace::shiftSelection(SlotDistance distance)
{
    SlotRect shifted = selectedSlots;
    shifted.track += distance.tracks;
    shifted.step += distance.steps;
    placeCursor({cursorPosition.track + distance.tracks, cursorPosition.step + distance.steps}, shifted);
}

void Workspace::showVelocityOfNoteAtCursor()
{
    const auto note = noteAtCursor();
    if (note && std::exchange(nextVelocity, note->velocity) != note->velocity)
        tellModeChanged();
}

void Workspace::showWhatChanged(const std::optional<HistoryStep>& change)
{
    if (change && change->pattern && *change->pattern != shownPatternId())
        showPattern(*change->pattern, firstPlaceInOrder(editor.song(), *change->pattern));
    showVelocityOfNoteAtCursor();
}

void Workspace::movePlayheadTo(int step)
{
    PlayPosition wanted = shownNow();
    wanted.step = step;
    if (playing)
        engine.jumpTo(wanted);
    else
        waitingPlayhead = wanted;
    followPlayback();
}

void Workspace::startPlaying()
{
    const auto from = toggles.isOn(Toggle::playFromPatternStart) ? PlayFrom::patternStart : PlayFrom::whereItStopped;
    const PlayPosition start = choosePlayStart(from, shownNow(), waitingPlayhead);
    const auto firstStep = firstPlayable(editor.song(), start, playOptions);
    if (!firstStep)
        return sayNothingToPlay();
    letGoOfNotes();
    if (!engine.play(*firstStep))
        return;
    playing = true;
    waitingPlayhead = *firstStep;
    followedPlace.reset();
    followPlayback();
}

void Workspace::stopPlaying()
{
    if (!playing || !engine.stop())
        return;
    waitingPlayhead = playhead();
    playing = false;
    followPlayback();
}

void Workspace::holdNotes(const SlotRect& slots)
{
    letGoOfNotes();
    if (playing)
        return;
    const Pattern& pattern = shownPattern();
    for (int track = slots.track; track < slots.track + slots.tracks; ++track)
        if (const auto* note = std::get_if<Note>(&pattern.at({track, slots.step})))
            heldTracks.set(static_cast<std::size_t>(track), engine.keyDown(track, *note));
}

void Workspace::letGoOfNotes()
{
    for (int track = 0; track < trackCount; ++track)
        if (const auto bit = static_cast<std::size_t>(track); heldTracks.test(bit))
            heldTracks.set(bit, !engine.keyUp(track));
}

void Workspace::sayNothingToPlay()
{
    listeners.call(
        [](Listener& listener) { listener.messageToShow("Nothing to play. There is a pattern break on step 1."); });
}

void Workspace::tellModeChanged()
{
    listeners.call([](Listener& listener) { listener.modeChanged(); });
}

} // namespace iconsequence
