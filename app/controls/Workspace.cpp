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
    if (toggles.isOn(Toggle::hearTappedNote) && !isPlaying())
        engine.soundSlot(shownPatternId(), cursorPosition);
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

void Workspace::stepBack()
{
    stepBy(-1);
}

void Workspace::stepForward()
{
    stepBy(1);
}

void Workspace::setMoveMode(bool shouldBeOn)
{
    if (std::exchange(moveMode, shouldBeOn) != shouldBeOn)
        tellModeChanged();
}

void Workspace::setDragging(bool isDragging)
{
    dragging = isDragging;
    followPlayback();
}

void Workspace::moveSelection(SlotDistance wanted)
{
    const SlotDistance distance = limitToGrid(selectedSlots, wanted);
    if (distance == SlotDistance{} || !apply(moveSlots(shownPatternId(), selectedSlots, distance)))
        return;
    SlotRect moved = selectedSlots;
    moved.track += distance.tracks;
    moved.step += distance.steps;
    placeCursor({cursorPosition.track + distance.tracks, cursorPosition.step + distance.steps}, moved);
}

void Workspace::setWriting(bool shouldWrite)
{
    if (std::exchange(writing, shouldWrite) != shouldWrite)
        tellModeChanged();
}

void Workspace::enterNote(Pitch pitch)
{
    const Note note{.pitch = pitch, .instrument = currentInstrument, .velocity = nextVelocity, .glide = false};
    if (apply(setSlot(shownPatternId(), cursorPosition, note)))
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

bool Workspace::isPlaying() const
{
    return !stopRequested && engine.playhead().state == PlayState::playing;
}

void Workspace::togglePlay()
{
    if (isPlaying())
        stopPlaying();
    else
        startPlaying();
}

void Workspace::backToStart()
{
    const PlayPosition start = startOfSong(editor.song());
    if (isPlaying())
        engine.play(start);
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
    return now.state == PlayState::playing && !stopRequested ? now.position : waitingPlayhead;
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
    const bool enginePlays = engine.playhead().state == PlayState::playing;
    const Playhead now = heard.heard();
    const bool heardPlays = now.state == PlayState::playing;
    const bool hasEnded = !enginePlays && !heardPlays;

    const bool endedByItself = hasEnded && toldPlaying && !stopRequested;
    if (endedByItself)
        waitingPlayhead = now.position;
    if (hasEnded) {
        stopRequested = false;
        followedPlace.reset();
    }

    // Only when playback enters a pattern, so that another one can be looked at in the meantime.
    const bool follows = heardPlays && !stopRequested && !dragging;
    if (follows && !(followedPlace && isSamePlace(*followedPlace, now.position))) {
        followedPlace = now.position;
        showPattern(now.position.pattern, now.position.orderIndex);
    }

    const bool plays = !stopRequested && (enginePlays || heardPlays);
    if (std::exchange(toldPlaying, plays) != plays)
        tellModeChanged();
    const PlayPosition position = playhead();
    if (std::exchange(toldPlayhead, position) != position)
        listeners.call([](Listener& listener) { listener.playheadMoved(); });
    if (endedByItself && now.state == PlayState::nothingToPlay)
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

void Workspace::stepBy(int steps)
{
    const SlotPosition next = stepCursor(cursorPosition, steps);
    placeCursor(next, SlotRect::single(next));
    showVelocityOfNoteAtCursor();
    if (toggles.isOn(Toggle::hearStep) && !isPlaying())
        engine.soundStep(shownPatternId(), cursorPosition.step);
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
    if (!isPlaying())
        waitingPlayhead = wanted;
    else if (step < playedStepCount(shownPattern()))
        engine.play(wanted);
    followPlayback();
}

void Workspace::startPlaying()
{
    const auto from = toggles.isOn(Toggle::playFromPatternStart) ? PlayFrom::patternStart : PlayFrom::whereItStopped;
    PlayPosition start = choosePlayStart(from, shownNow(), waitingPlayhead);
    if (start.step >= playedStepCount(shownPattern()))
        start = shownNow(); // A break was put before the place where it stopped.

    const auto firstStep = firstPlayable(editor.song(), start, playOptions);
    if (!firstStep)
        return sayNothingToPlay();
    stopRequested = false;
    followedPlace.reset();
    waitingPlayhead = *firstStep;
    engine.play(*firstStep);
    followPlayback();
}

void Workspace::stopPlaying()
{
    if (!isPlaying())
        return;
    waitingPlayhead = playhead();
    stopRequested = true;
    engine.stop();
    followPlayback();
}

void Workspace::sayNothingToPlay()
{
    const juce::String message = isLooping() || !shownOrderIndex()
                                     ? "Nothing to play. This pattern starts with a pattern break."
                                     : "Nothing to play. Every pattern starts with a pattern break.";
    listeners.call([&](Listener& listener) { listener.messageToShow(message); });
}

void Workspace::tellModeChanged()
{
    listeners.call([](Listener& listener) { listener.modeChanged(); });
}

} // namespace iconsequence
