#include "Workspace.h"

#include "core/playback/SongNames.h"
#include "core/playback/Timing.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace iconsequence {

namespace {

constexpr double millisecondsPerSecond = 1000;
constexpr std::chrono::milliseconds chosenSoundLength{500};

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

/// What to show after an edit. A place in the order stays the same place, so when its pattern is
/// removed the next one moves up into view, or the one before it at the end of the song.
PlayPosition stillShown(const Song& song, const PlayPosition& shown)
{
    if (!shown.orderIndex)
        return song.findPattern(shown.pattern) ? shown : startOfSong(song);
    const int place = std::clamp(*shown.orderIndex, 0, static_cast<int>(song.order.size()) - 1);
    return {song.order.at(static_cast<std::size_t>(place)), place, 0};
}

/// The same place under its new number. When it is gone, the position stays as it is.
PlayPosition afterEdit(PlayPosition position, const std::vector<SongPlace>& before, const std::vector<SongPlace>& after)
{
    const auto identity = identityAt(before, position.orderIndex);
    if (const auto place = identity ? findPlace(after, *identity) : std::nullopt)
        position.orderIndex = place;
    return position;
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
      held(engineToUse),
      toldPlayhead(shown)
{
    knownOrder = editor.song().order;
    waitAt(shown);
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
    sendPlayOptions();
    listeners.call([](Listener& listener) { listener.shownPatternChanged(); });
}

void Workspace::goToPlace(int place)
{
    const auto& order = editor.song().order;
    if (!contains({0, static_cast<int>(order.size()) - 1}, place))
        return;
    showPattern(order[static_cast<std::size_t>(place)], place);
    if (const auto selected = group(); selected && !contains(*selected, place))
        setGroup(std::nullopt);
    if (playing)
        jump(place, [&] { return engine.jumpToPlace(place); });
}

std::optional<PlaceRange> Workspace::group() const
{
    const auto& order = editor.song().order;
    if (!selectedGroup || areSamePlaces(knownOrder, order))
        return selectedGroup;
    return groupAfterEdit(*selectedGroup, knownOrder, order);
}

void Workspace::setGroup(std::optional<PlaceRange> places)
{
    const auto& order = editor.song().order;
    if (places && (places->first < 0 || places->last < places->first || places->last >= std::ssize(order)))
        return;
    followSong();
    if (std::exchange(selectedGroup, places) == places)
        return;
    sendPlayOptions();
    tellModeChanged();
}

Status Workspace::openSong(Song song)
{
    // Both before the song is replaced: a damaged song must not end playback, and a new one must not play.
    if (const auto problem = findProblem(song))
        return Error{ErrorKind::refused, *problem};
    if (!stopPlaying())
        return Error{ErrorKind::refused,
                     "The sound is not responding right now, so the song was not opened. Try again."};
    groupEditsOf(nullptr);
    if (Status opened = editor.open(std::move(song)); !opened)
        return opened;
    held.letGoOfAll();
    setGroup(std::nullopt);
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
    if (toggles.isOn(Toggle::hearTappedNote))
        soundSlot(position);
    else
        letGoOfNotes();
}

void Workspace::soundSlot(SlotPosition position)
{
    held.letGo(std::exchange(slotPress, holdNotes(SlotRect::single(position))));
}

void Workspace::tryPitch(SlotPosition position, Pitch pitch)
{
    letGoOfNotes();
    triedPitch = TriedPitch{shownPattern().identity, position, pitch};
    playTriedPitch();
    if (const Note* note = noteAt(position)) {
        Note tried = *note;
        tried.pitch = pitch;
        slotPress = held.newPress();
        held.sound(slotPress, position.track, tried, layerOfGrid());
    }
}

/// Gives the engine a copy of the song with that pitch. Only the engine gets it, so undo and files never see it.
void Workspace::playTriedPitch()
{
    if (!triedPitch)
        return;
    auto song = std::make_shared<Song>(editor.song());
    const auto pattern = std::ranges::find(song->patterns, triedPitch->pattern, &Pattern::identity);
    if (pattern == song->patterns.end())
        return;
    if (Note* note = std::get_if<Note>(&pattern->at(triedPitch->slot))) {
        note->pitch = triedPitch->pitch;
        engine.setSong(std::move(song));
    }
}

void Workspace::forgetTriedPitch()
{
    if (std::exchange(triedPitch, std::nullopt))
        engine.setSong(editor.snapshot());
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
    held.sound(beatPreviews, position.track, *note, layerOfGrid(), std::chrono::milliseconds(std::lround(beat)));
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
    const bool isHeard = toggles.isOn(Toggle::hearStep) && !playing;
    held.letGo(std::exchange(stepPress, isHeard ? holdNotes(wholeStep) : Press::none));
    return stepPress;
}

Press Workspace::pressNote(const Note& note)
{
    const Press press = held.newPress();
    held.sound(press, cursorPosition.track, note, Layer::main);
    return press;
}

Press Workspace::pressKey(Pitch pitch)
{
    const Press press = pressNote(nextNote(pitch));
    if (writing && !dragging)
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
    if (!dragging) {
        letGoOfNotes();
        forgetTriedPitch();
    }
    followPlayback();
}

void Workspace::dropSelection(SlotDistance wanted, DragAction action)
{
    const SlotDistance distance = limitToGrid(selectedSlots, wanted);
    if (distance == SlotDistance{})
        return;
    const PatternId pattern = shownPatternId();
    if (change(action == DragAction::move ? moveSlots(pattern, selectedSlots, distance)
                                          : copySlots(pattern, selectedSlots, distance)))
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
    held.sound(beatPreviews, cursorPosition.track, note, Layer::main, chosenSoundLength);
}

bool Workspace::isNoteSelected() const
{
    return std::ranges::any_of(copySlots(shownPattern(), selectedSlots).slots,
                               [](const Slot& slot) { return std::holds_alternative<Note>(slot); });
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
    if (!pasteAt(cursorPosition, *clipboard))
        return;
    const SlotPosition next = stepCursor(cursorPosition, clipboard->steps);
    placeCursor(next, SlotRect::single(next));
}

void Workspace::copySelectionTo(SlotPosition topLeft)
{
    if (pasteAt(topLeft, copySlots(shownPattern(), selectedSlots)))
        showVelocityOfNoteAtCursor();
}

bool Workspace::pasteAt(SlotPosition topLeft, const SlotBlock& block)
{
    const Gaps gaps = toggles.isOn(Toggle::pastedGapsErase) ? Gaps::erase : Gaps::keep;
    return change(pasteSlots(shownPatternId(), topLeft, block, {.gaps = gaps}));
}

void Workspace::transpose(int semitones)
{
    change(transposeSlots(shownPatternId(), selectedSlots, semitones));
}

void Workspace::rotate(int steps)
{
    change(rotateSlots(shownPatternId(), selectedSlots, steps));
}

void Workspace::setInstrumentOfNotes()
{
    change(iconsequence::setInstrumentOfNotes(shownPatternId(), selectedSlots, currentInstrument));
}

void Workspace::undo()
{
    goThroughHistory([this] { return editor.undo(); });
}

void Workspace::redo()
{
    goThroughHistory([this] { return editor.redo(); });
}

void Workspace::togglePlay()
{
    if (!playing)
        startPlaying();
    else if (!stopPlaying())
        sayEngineIsBehind();
}

void Workspace::backToStart()
{
    PlayPosition start = startOfSong(editor.song());
    if (playing)
        start = firstPlayable(editor.song(), start, {}).value_or(start);
    showPattern(start.pattern, start.orderIndex);
    // A jump and not a new start, so that nothing that sounds is cut off.
    if (!playing || jump(start.orderIndex, [&] { return engine.jumpTo(start); }))
        waitAt(start);
    followPlayback();
}

void Workspace::setLooping(bool shouldLoop)
{
    if (looping == shouldLoop)
        return;
    looping = shouldLoop;
    if (!sendPlayOptions()) {
        looping = !shouldLoop;
        return sayEngineIsBehind();
    }
    tellModeChanged();
}

std::optional<PlaceRange> Workspace::loopedPlaces() const
{
    if (!looping)
        return std::nullopt;
    if (const auto selected = group())
        return selected;
    const auto place = shownOrderIndex();
    return place ? std::optional(PlaceRange{*place, *place}) : std::nullopt;
}

PlayOptions Workspace::playOptions() const
{
    return {.loopPattern = looping, .group = loopedPlaces()};
}

/// Call it after anything that playOptions() depends on, and before anything that moves playback. False while
/// the engine has no room for them. followPlayback() sends them later, because the engine makes room by carrying
/// out commands, and heardChanges tells that.
bool Workspace::sendPlayOptions()
{
    const PlayOptions wanted = playOptions();
    const bool isKnown =
        engineOptions && engineOptions->loopPattern == wanted.loopPattern && engineOptions->group == wanted.group;
    if (isKnown)
        return true;
    if (!engine.setOptions(wanted))
        return false;
    engineOptions = wanted;
    return true;
}

PlayPosition Workspace::playhead() const
{
    const Playhead& now = heard.heard();
    const bool isHeard = isPlayHeard() && now.state == PlayState::playing;
    return isHeard ? followed.withNumberNow(now) : waitingPlayhead;
}

bool Workspace::isPlayHeard() const
{
    return playing && heard.heard().command >= playCommand;
}

bool Workspace::isPlayheadShown() const
{
    return isSamePlace(playhead(), shownNow());
}

/// Whether the place that plays is on screen, and not another one that somebody looks at meanwhile.
bool Workspace::watchesPlayback() const
{
    return playing && followed.isNowAt(shown);
}

bool Workspace::change(const Command& command, HeldSlider slider)
{
    groupEditsOf(slider);
    const Status status = editor.apply(command);
    if (!status)
        say(juce::String::fromUTF8(status.error().message.c_str()));
    followSong(); // At once, because the engine has the song by now, and its places may have moved.
    return status.ok();
}

void Workspace::say(const juce::String& message)
{
    listeners.call([&](Listener& listener) { listener.messageToShow(message); });
}

void Workspace::takeBack(const juce::String& message)
{
    listeners.call([&](Listener& listener) { listener.messageToTakeBack(message); });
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

/// After an edit of the order, the place that plays stays on screen, wherever it is now. Otherwise the screen
/// stays at its number.
void Workspace::followSong()
{
    playTriedPitch(); // Because the engine has just got the song without it.
    const auto& order = editor.song().order;
    const PlayPosition before = shown;
    if (watchesPlayback())
        shown = afterEdit(shown, knownOrder, order);
    shown = shownNow();
    const bool showsAnother = shown != before;
    const bool isGroupElsewhere = std::exchange(selectedGroup, group()) != selectedGroup;
    if (!areSamePlaces(knownOrder, order)) {
        if (const auto place = waitingPlace ? findPlace(order, *waitingPlace) : std::nullopt)
            waitingPlayhead.orderIndex = place;
        knownOrder = order;
        followed.moveTo(order, engine.commandsSent());
        // Sent again, because `followed` needs a command while the song plays, and because the engine moves its
        // group along with the edit, but not always as we do.
        if (playing || (engineOptions && engineOptions->group))
            engineOptions.reset();
        sendPlayOptions();
    }
    if (showsAnother)
        listeners.call([](Listener& listener) { listener.shownPatternChanged(); });
    if (isGroupElsewhere)
        tellModeChanged();
}

void Workspace::followPlayback()
{
    sendPlayOptions();
    tellOfRefusal();
    const Playhead now = heard.heard();
    const bool isHeard = isPlayHeard() && now.state == PlayState::playing;
    const bool hasEnded = isPlayHeard() && !isHeard;
    if (hasEnded) {
        playing = false;
        waitAt(followed.withNumberNow(now));
    }
    if (isHeard)
        followTo(now);

    if (std::exchange(toldPlaying, playing) != playing)
        tellModeChanged();
    const PlayPosition position = playhead();
    if (std::exchange(toldPlayhead, position) != position)
        listeners.call([](Listener& listener) { listener.playheadMoved(); });
    if (hasEnded && now.state == PlayState::nothingToPlay)
        sayNothingToPlay();
}

/// Shows a pattern when playback enters it, and only then, so that another one can be looked at in the meantime.
void Workspace::followTo(const Playhead& now)
{
    // A pattern that was taken out of the song plays on to its end, but there is nothing to show of it.
    if (!editor.song().findPattern(now.position.pattern))
        return;
    if (!followed.isStillAt(now)) {
        followed = HeardPlace(now.position, editor.song().order);
        hasEnteredPattern = true;
    }
    const bool jumpsFirst = now.command < jumpCommand || now.isJumpWaiting;
    if (jumpsFirst || dragging)
        return;
    // When the place on screen loops, playback follows the screen. If the screen also followed playback, which is
    // heard a moment late, the two could chase each other round.
    const bool screenLeads = looping && !group() && shownOrderIndex();
    if (!std::exchange(hasEnteredPattern, false) || screenLeads || followed.isGone())
        return;
    const PlayPosition entered = followed.withNumberNow(now);
    showPattern(entered.pattern, entered.orderIndex);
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

/// Undoes or redoes something, and shows it.
void Workspace::goThroughHistory(const std::function<std::optional<HistoryStep>()>& step)
{
    groupEditsOf(nullptr);
    followSong(); // The last edit may be so new that nothing has told of it yet.
    const PlayPosition before = shownNow();
    const bool watched = watchesPlayback();
    const auto change = step();
    followSong();
    if (!change)
        return;
    // Someone who watched a place that is gone now goes on watching its pattern, if the song has it elsewhere.
    const PatternId pattern = change->pattern.value_or(before.pattern);
    const auto place = placeOf(editor.song(), pattern, before.orderIndex.value_or(0));
    if (pattern != shownPatternId() && (change->pattern || (watched && place)))
        showPattern(pattern, place);
    showVelocityOfNoteAtCursor();
}

void Workspace::movePlayheadTo(int step)
{
    PlayPosition wanted = shownNow();
    wanted.step = step;
    if (playing)
        jump(wanted.orderIndex, [&] { return engine.jumpTo(wanted); });
    else
        waitAt(wanted);
    followPlayback();
}

void Workspace::startPlaying()
{
    const auto from = toggles.isOn(Toggle::playFromPatternStart) ? PlayFrom::patternStart : PlayFrom::whereItStopped;
    const PlayPosition start = choosePlayStart(from, shownNow(), waitingPlayhead);
    const auto firstStep = firstPlayable(editor.song(), start, playOptions());
    if (!firstStep)
        return sayNothingToPlay();
    if (!sendPlayOptions() || !endPreviewsAndPlay(*firstStep))
        return sayEngineIsBehind();
    playing = true;
    waitAt(*firstStep);
    followed = HeardPlace(*firstStep, editor.song().order);
    hasEnteredPattern = true;
    followPlayback();
}

/// Passes a jump on to the engine, or says that it cannot take one now. Show the place first, because it is what
/// Loop repeats.
bool Workspace::jump(std::optional<int> place, const std::function<bool()>& askEngine)
{
    if (!sendPlayOptions() || !askEngine()) {
        sayEngineIsBehind();
        return false;
    }
    jumpCommand = engine.commandsSent();
    rememberGoal(place);
    return true;
}

void Workspace::rememberGoal(std::optional<int> place)
{
    goal = identityAt(editor.song().order, place);
}

/// Says so when playback could not go to a place because an edit took it out of the song just before.
/// A step after a pattern break is also refused, but then the tap was for the cursor alone.
void Workspace::tellOfRefusal()
{
    if (!engine.takeRefusedJump() || !goal)
        return;
    const auto& order = editor.song().order;
    if (std::ranges::find(order, *goal, &SongPlace::identity) == order.end())
        say("Playback did not go there, because that position is no longer in the song.");
}

/// Does both or neither. The previews end first, because the song's first note could glide from one.
bool Workspace::endPreviewsAndPlay(const PlayPosition& start)
{
    const std::array previews{slotPress, stepPress, beatPreviews};
    int commandsNeeded = 1;
    for (const Press preview : previews)
        commandsNeeded += held.commandsToLetGo(preview);
    if (!engine.hasRoomFor(commandsNeeded))
        return false;
    for (const Press preview : previews)
        held.letGo(preview);
    if (!engine.play(start))
        return false;
    playCommand = engine.commandsSent();
    rememberGoal(start.orderIndex);
    return true;
}

bool Workspace::stopPlaying()
{
    if (!playing)
        return true;
    if (!engine.stop())
        return false;
    waitAt(playhead());
    playing = false;
    followPlayback();
    return true;
}

/// Leaves the playhead here while nothing plays, unless the song has no such pattern.
void Workspace::waitAt(const PlayPosition& position)
{
    if (!editor.song().findPattern(position.pattern))
        return;
    waitingPlayhead = position;
    waitingPlace = identityAt(editor.song().order, position.orderIndex);
}

Press Workspace::holdNotes(const SlotRect& slots)
{
    const Press press = held.newPress();
    for (int track = slots.track; track < slots.track + slots.tracks; ++track)
        if (const Note* note = noteAt({track, slots.step}))
            held.sound(press, track, *note, layerOfGrid());
    return press;
}

/// While the song plays, what the grid lets hear sounds beside it, so that the song loses nothing.
Layer Workspace::layerOfGrid() const
{
    return playing ? Layer::preview : Layer::main;
}

const Note* Workspace::noteAt(SlotPosition position) const
{
    return std::get_if<Note>(&shownPattern().at(position));
}

void Workspace::sayNothingToPlay()
{
    say("Nothing to play. There is a pattern break on step 1.");
}

/// For something that the engine had no room for.
void Workspace::sayEngineIsBehind()
{
    say("The sound is not responding right now. Try again in a moment.");
}

void Workspace::tellModeChanged()
{
    listeners.call([](Listener& listener) { listener.modeChanged(); });
}

} // namespace iconsequence
