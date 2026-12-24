#include "Workspace.h"

#include "core/playback/Timing.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace iconsequence {

namespace {

constexpr double millisecondsPerSecond = 1000;

bool isSamePlace(const PlayPosition& a, const PlayPosition& b)
{
    return a.pattern == b.pattern && a.orderIndex == b.orderIndex;
}

/// Where the order has this pattern, as close to a place as possible.
std::optional<int> placeOf(const Song& song, PatternId pattern, int near)
{
    std::optional<int> nearest;
    for (int place = 0; place < static_cast<int>(song.order.size()); ++place)
        if (song.order[static_cast<std::size_t>(place)] == pattern)
            if (!nearest || std::abs(place - near) < std::abs(*nearest - near))
                nearest = place;
    return nearest;
}

/// Whether playback is still in the same run through a pattern, and only the pattern's place in the order has
/// changed, because of an edit. A pattern that begins does so on step 1.
bool playsOn(const Song& song, const PlayPosition& before, const PlayPosition& now)
{
    if (now.pattern != before.pattern || now.step < before.step)
        return false;
    // Twice step 1 is a new run only in a pattern of one step.
    return now.step > 0 || canPlay(song, {now.pattern, now.orderIndex, 1});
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
                     Toggles& togglesToUse)
    : editor(editorToUse),
      engine(engineToUse),
      heard(heardToUse),
      heardChanges(heardChangesToFollow),
      songChanges(songChangesToFollow),
      toggles(togglesToUse),
      shown(startOfSong(editor.song())),
      waitingPlayhead(shown),
      recorder(editorToUse, engineToUse),
      held(engineToUse),
      toldPlayhead(shown)
{
    heardChanges.addChangeListener(this);
    songChanges.addChangeListener(this);
    toggles.addListener(this);
    recorder.onProblem = [this](const juce::String& message) { say(message); };
    togglesChanged();
}

Workspace::~Workspace()
{
    toggles.removeListener(this);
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
    // Both before the song is replaced: a damaged song must not end playback, and a new one must not play.
    if (const auto problem = findProblem(song))
        return Error{ErrorKind::refused, *problem};
    if (!stopPlaying())
        return Error{ErrorKind::refused, "The sound cannot keep up right now, so the song was not opened. Try again."};
    groupEditsOf(nullptr);
    recorder.endNow();
    if (Status opened = editor.open(std::move(song)); !opened)
        return opened;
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

void Workspace::hearSlot(SlotPosition position)
{
    const bool isHeard = toggles.isOn(Toggle::hearTappedNote);
    held.letGo(std::exchange(slotPress, isHeard ? holdNotes(SlotRect::single(position)) : Press::none));
}

void Workspace::letGoOfNotes()
{
    held.letGo(std::exchange(slotPress, Press::none));
}

void Workspace::step(int steps)
{
    moveCursorBy(steps);
    if (!toggles.isOn(Toggle::hearStep) || playing)
        return;
    const double beat = stepsPerBeat * framesPerStep(editor.song().tempo, millisecondsPerSecond);
    for (int track = 0; track < trackCount; ++track)
        if (const Note* note = noteAt({track, cursorPosition.step}))
            held.soundFor(std::chrono::milliseconds(std::lround(beat)), beatPreviews, track, *note);
}

Press Workspace::pressStep(int steps)
{
    moveCursorBy(steps);
    const SlotRect wholeStep{.track = 0, .step = cursorPosition.step, .tracks = trackCount, .steps = 1};
    const bool isHeard = toggles.isOn(Toggle::hearStep);
    held.letGo(std::exchange(stepPress, isHeard ? holdNotes(wholeStep) : Press::none));
    return stepPress;
}

Press Workspace::pressNote(const Note& note)
{
    const Press press = held.newPress();
    held.sound(press, cursorPosition.track, note);
    return press;
}

Press Workspace::pressKey(Pitch pitch, Moment when)
{
    const int track = cursorPosition.track;
    const Press press = held.newPress();
    if (isRecording()) {
        // One key is recorded at a time. On its own track a new one takes over, without a stop in between.
        if (track != std::exchange(recordedTrack, track))
            held.letGo(recordedPress, when);
        recordedPress = press;
        showWhatPlays();
    }
    held.sound(press, track, nextNote(pitch), when);
    if (writing && !isRecording() && !dragging)
        enterNote(pitch);
    return press;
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
    if (change(drop))
        shiftSelection(distance);
}

void Workspace::setWriting(bool shouldWrite)
{
    if (std::exchange(writing, shouldWrite) == shouldWrite)
        return;
    followRecording();
    tellModeChanged();
}

void Workspace::setRecordOn(bool shouldRecord)
{
    if (std::exchange(recordOn, shouldRecord) == shouldRecord)
        return;
    followRecording();
    tellModeChanged();
    if (recordOn && !writing)
        say("To record what you play, turn on Write as well.");
}

Note Workspace::nextNote(Pitch pitch) const
{
    return {.pitch = pitch, .instrument = currentInstrument, .velocity = nextVelocity, .glide = false};
}

void Workspace::enterNote(Pitch pitch)
{
    if (change(setSlot(shownPatternId(), cursorPosition, nextNote(pitch))))
        moveCursorAfterEntry();
}

void Workspace::enterStop()
{
    if (change(setSlot(shownPatternId(), cursorPosition, Stop{})))
        moveCursorAfterEntry();
}

void Workspace::enterBreak()
{
    change(setSlot(shownPatternId(), cursorPosition, PatternBreak{}));
}

std::optional<Note> Workspace::noteAtCursor() const
{
    const Note* note = noteAt(cursorPosition);
    return note ? std::optional(*note) : std::nullopt;
}

void Workspace::setVelocity(Velocity velocity, HeldSlider slider)
{
    const bool wholeSelection = toggles.isOn(Toggle::velocityChangesSelection);
    const SlotRect slots = wholeSelection ? selectedSlots : SlotRect::single(cursorPosition);
    nextVelocity = velocity;
    if (!isRecording())
        change(iconsequence::setVelocity(shownPatternId(), slots, velocity), slider);
    tellModeChanged();
}

void Workspace::setGlideAtCursor(bool shouldGlide)
{
    change(setGlide(shownPatternId(), SlotRect::single(cursorPosition), shouldGlide));
}

void Workspace::setInstrument(InstrumentNumber instrument)
{
    if (std::exchange(currentInstrument, instrument) != instrument)
        tellModeChanged();
}

void Workspace::clear()
{
    change(clearSlots(shownPatternId(), selectedSlots));
}

void Workspace::cut()
{
    copy();
    change(cutSlots(shownPatternId(), selectedSlots));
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
    if (!change(pasteSlots(shownPatternId(), cursorPosition, *clipboard, {.gaps = gaps})))
        return;
    const SlotPosition next = stepCursor(cursorPosition, clipboard->steps);
    placeCursor(next, SlotRect::single(next));
}

void Workspace::transpose(int semitones)
{
    change(transposeSlots(shownPatternId(), selectedSlots, semitones));
}

void Workspace::rotate(int steps)
{
    change(rotateSlots(shownPatternId(), selectedSlots, steps));
}

void Workspace::undo()
{
    goThroughHistory(&Editor::undo);
}

void Workspace::redo()
{
    goThroughHistory(&Editor::redo);
}

void Workspace::goThroughHistory(std::optional<HistoryStep> (Editor::*undoOrRedo)())
{
    groupEditsOf(nullptr);
    recorder.endNow(); // So that undo takes back all that was recorded. If the song still plays, a new take begins.
    const PlayPosition before = shownNow();
    showWhatChanged((editor.*undoOrRedo)(), before);
    followRecording();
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
    PlayPosition start = startOfSong(editor.song());
    if (playing) {
        // A jump and not a new start, so that nothing that sounds is cut off.
        const auto firstStep = firstPlayable(editor.song(), start, {});
        if (!firstStep || !engine.jumpTo(*firstStep))
            return;
        start = *firstStep;
    }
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
    recorder.setPlayOptions(playOptions);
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

bool Workspace::change(const Command& command, HeldSlider slider)
{
    groupEditsOf(slider);
    const Status status = editor.apply(command);
    if (!status)
        say(juce::String::fromUTF8(status.error().message.c_str()));
    return status.ok();
}

void Workspace::say(const juce::String& message)
{
    listeners.call([&](Listener& listener) { listener.messageToShow(message); });
}

void Workspace::letGoOfSlider(HeldSlider slider)
{
    if (groupedSlider == slider)
        groupEditsOf(nullptr);
}

void Workspace::groupEditsOf(HeldSlider slider)
{
    if (groupedSlider == slider)
        return;
    if (groupedSlider)
        editor.endGroup();
    if (slider)
        editor.beginGroup();
    groupedSlider = slider;
}

void Workspace::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &songChanges)
        followSong();
    else
        followPlayback();
}

void Workspace::togglesChanged()
{
    recorder.setOldNotes(toggles.isOn(Toggle::recordingWipes) ? OldNotes::wipe : OldNotes::keep);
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
    if (playing && isHeard) {
        const bool stays =
            followed && (isSamePlace(*followed, now.position) || playsOn(editor.song(), *followed, now.position));
        hasEnteredPattern = hasEnteredPattern || !stays;
        followed = now.position;
        if (!dragging && std::exchange(hasEnteredPattern, false))
            showPattern(now.position.pattern, now.position.orderIndex);
    }

    followRecording();

    if (std::exchange(toldPlaying, playing) != playing)
        tellModeChanged();
    const PlayPosition position = playhead();
    if (std::exchange(toldPlayhead, position) != position)
        listeners.call([](Listener& listener) { listener.playheadMoved(); });
    if (hasEnded && now.state == PlayState::nothingToPlay)
        sayNothingToPlay();
}

void Workspace::followRecording()
{
    recorder.setCollecting(recordOn && writing);
    if (!isRecording())
        return recorder.end();
    if (!recorder.isRunning()) {
        recorder.begin();
        showWhatPlays();
    }
    if (dragging || !isPlayheadShown())
        return;
    const SlotPosition here{cursorPosition.track, playhead().step};
    placeCursor(here, SlotRect::single(here));
}

void Workspace::showWhatPlays()
{
    const PlayPosition now = playhead();
    if (!dragging)
        showPattern(now.pattern, now.orderIndex);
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
    placeCursor({shifted.track, shifted.step}, shifted);
}

void Workspace::showVelocityOfNoteAtCursor()
{
    const auto note = noteAtCursor();
    if (note && std::exchange(nextVelocity, note->velocity) != note->velocity)
        tellModeChanged();
}

void Workspace::showWhatChanged(const std::optional<HistoryStep>& change, const PlayPosition& before)
{
    if (!change)
        return;
    // After a change of the order alone, the same place stays on screen. But someone who watches the pattern
    // that plays goes on watching it, wherever it is now.
    const bool watchesPlayback = playing && followed && isSamePlace(*followed, before);
    const PatternId pattern = change->pattern.value_or(before.pattern);
    const auto place = placeOf(editor.song(), pattern, before.orderIndex.value_or(0));
    if (pattern != shownPatternId() && (change->pattern || (watchesPlayback && place)))
        showPattern(pattern, place);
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
    held.letGo(std::exchange(stepPress, Press::none));
    held.letGo(beatPreviews);
    if (!engine.play(*firstStep))
        return;
    playing = true;
    waitingPlayhead = *firstStep;
    followed.reset();
    followPlayback();
}

bool Workspace::stopPlaying()
{
    if (!playing)
        return true;
    if (!engine.stop())
        return false;
    waitingPlayhead = playhead();
    playing = false;
    followPlayback();
    return true;
}

Press Workspace::holdNotes(const SlotRect& slots)
{
    if (playing)
        return Press::none;
    const Press press = held.newPress();
    for (int track = slots.track; track < slots.track + slots.tracks; ++track)
        if (const Note* note = noteAt({track, slots.step}))
            held.sound(press, track, *note);
    return press;
}

const Note* Workspace::noteAt(SlotPosition position) const
{
    return std::get_if<Note>(&shownPattern().at(position));
}

void Workspace::sayNothingToPlay()
{
    say("Nothing to play. There is a pattern break on step 1.");
}

void Workspace::tellModeChanged()
{
    listeners.call([](Listener& listener) { listener.modeChanged(); });
}

} // namespace iconsequence
