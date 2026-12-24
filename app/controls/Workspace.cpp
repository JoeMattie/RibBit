#include "Workspace.h"

#include "core/playback/Timing.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace iconsequence {

namespace {

constexpr double millisecondsPerSecond = 1000;
constexpr std::chrono::milliseconds chosenSoundLength{500};

bool isSamePlace(const PlayPosition& a, const PlayPosition& b)
{
    return a.pattern == b.pattern && a.orderIndex == b.orderIndex;
}

std::optional<int> firstPlaceInOrder(const Song& song, PatternId pattern)
{
    const auto found = std::ranges::find(song.order, pattern, &SongPlace::pattern);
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
      held(engineToUse),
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

void Workspace::soundSlotForABeat(SlotPosition position)
{
    const Note* note = noteAt(position);
    if (!note) // Such a slot must not take its track from a key that is held.
        return;
    const double beat = stepsPerBeat * framesPerStep(editor.song().tempo, millisecondsPerSecond);
    held.sound(beatPreviews, position.track, *note, std::chrono::milliseconds(std::lround(beat)));
}

void Workspace::step(int steps)
{
    moveCursorBy(steps);
    if (!toggles.isOn(Toggle::hearStep) || playing)
        return;
    for (int track = 0; track < trackCount; ++track)
        soundSlotForABeat({track, cursorPosition.step});
}

Press Workspace::pressStep(int steps)
{
    moveCursorBy(steps);
    const SlotRect wholeStep{.track = 0, .step = cursorPosition.step, .tracks = trackCount, .steps = 1};
    const bool isHeard = toggles.isOn(Toggle::hearStep);
    held.letGo(std::exchange(stepPress, isHeard ? holdNotes(wholeStep) : Press::none));
    return stepPress;
}

Press Workspace::pressKey(Pitch pitch)
{
    const Press press = held.newPress();
    held.sound(press, cursorPosition.track, nextNote(pitch));
    if (writing)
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
    if (std::exchange(writing, shouldWrite) != shouldWrite)
        tellModeChanged();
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

void Workspace::hearChosenSound(const Note& note)
{
    if (playing || held.isHeld(cursorPosition.track))
        return;
    held.sound(beatPreviews, cursorPosition.track, note, chosenSoundLength);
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
    groupEditsOf(nullptr);
    showWhatChanged(editor.undo());
}

void Workspace::redo()
{
    groupEditsOf(nullptr);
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
    if (playing && !goOnFrom(start))
        return sayEngineIsBehind();
    waitingPlayhead = start;
    showPattern(start.pattern, start.orderIndex);
    followPlayback();
}

void Workspace::setLooping(bool shouldLoop)
{
    if (playOptions.loopPattern == shouldLoop)
        return;
    PlayOptions wanted = playOptions;
    wanted.loopPattern = shouldLoop;
    if (!engine.setOptions(wanted))
        return sayEngineIsBehind();
    playOptions = wanted;
    tellModeChanged();
}

PlayPosition Workspace::playhead() const
{
    const Playhead& now = heard.heard();
    return isPlayHeard() && now.state == PlayState::playing ? now.position : waitingPlayhead;
}

/// Whether the ears have got to the last Play. Until then, what is heard tells nothing about it.
bool Workspace::isPlayHeard() const
{
    return playing && heard.heard().command >= playCommand;
}

bool Workspace::isPlayheadShown() const
{
    return isSamePlace(playhead(), shownNow());
}

bool Workspace::change(const Command& command, HeldSlider slider)
{
    groupEditsOf(slider);
    const Status status = editor.apply(command);
    if (!status) {
        const juce::String message = juce::String::fromUTF8(status.error().message.c_str());
        listeners.call([&](Listener& listener) { listener.messageToShow(message); });
    }
    return status.ok();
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

void Workspace::followSong()
{
    const PlayPosition now = shownNow();
    if (std::exchange(shown, now) != now)
        listeners.call([](Listener& listener) { listener.shownPatternChanged(); });
}

void Workspace::followPlayback()
{
    const Playhead now = heard.heard();
    const bool isHeard = isPlayHeard() && now.state == PlayState::playing;
    const bool hasEnded = isPlayHeard() && !isHeard;
    if (hasEnded) {
        playing = false;
        if (editor.song().findPattern(now.position.pattern)) // There is none when nothing has ever played.
            waitingPlayhead = now.position;
    }

    // Only when playback enters a pattern, so that another one can be looked at in the meantime.
    const bool entersPattern = !followedPlace || !isSamePlace(*followedPlace, now.position);
    if (isHeard && !dragging && entersPattern) {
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
    placeCursor({shifted.track, shifted.step}, shifted);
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
    held.letGo(std::exchange(stepPress, Press::none));
    held.letGo(beatPreviews);
    if (!playFrom(*firstStep))
        return sayEngineIsBehind();
    playing = true;
    waitingPlayhead = *firstStep;
    followedPlace.reset();
    followPlayback();
}

bool Workspace::playFrom(const PlayPosition& start)
{
    const bool isAccepted = engine.play(start);
    if (isAccepted)
        playCommand = engine.commandsSent();
    return isAccepted;
}

bool Workspace::goOnFrom(const PlayPosition& start)
{
    const bool isAccepted = engine.goOnFrom(start);
    if (isAccepted)
        playCommand = engine.commandsSent();
    return isAccepted;
}

void Workspace::stopPlaying()
{
    if (!playing)
        return;
    if (!engine.stop())
        return sayEngineIsBehind();
    waitingPlayhead = playhead();
    playing = false;
    followPlayback();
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
    listeners.call(
        [](Listener& listener) { listener.messageToShow("Nothing to play. There is a pattern break on step 1."); });
}

/// For a press of a button that the engine had no room for. It has done nothing.
void Workspace::sayEngineIsBehind()
{
    const juce::String message = "The sound is not responding right now. Try again in a moment.";
    listeners.call([&](Listener& listener) { listener.messageToShow(message); });
}

void Workspace::tellModeChanged()
{
    listeners.call([](Listener& listener) { listener.modeChanged(); });
}

} // namespace iconsequence
