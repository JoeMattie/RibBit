#include "Workspace.h"
#include "../grid/StopLines.h"
#include "SilentNotes.h"
#include "WheelNotches.h"

#include "core/playback/SilentTracks.h"
#include "core/playback/SongNames.h"
#include "core/playback/Timing.h"
#include "synth/instruments/ControlTable.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ranges>
#include <utility>

namespace iconsequence {

namespace {

/// Whether a file keeps this value as it is. The commands in core know that only for the tracks and Master, and this says
/// yes for them.
bool isInControlTable(const ControlName& name, const ControlValue& value)
{
    if (name.owner != ControlName::Owner::instrument && name.owner != ControlName::Owner::ownInstrument)
        return true;
    const auto control = findControl(name.setting);
    if (!control)
        return false;
    const ControlInfo& info = controlInfo(*control);
    const auto usable = valueFrom(info, value);
    return usable && toStore(info, *usable) == value;
}

// Glide belongs to the whole note. Never change another control's curve.
bool canSetSweepGlide(const AutomationNote& note, const ControlName& control, int row)
{
    if (note.changes.empty())
        return true;
    if (note.changes.size() != 1)
        return false;
    const auto stored = ControlName::from(note.changes.begin()->first);
    return stored && stored->inRow(row) == control.inRow(row);
}

constexpr double millisecondsPerSecond = 1000;
constexpr std::chrono::milliseconds chosenSoundLength{500};
constexpr Press shortPresetPress{-1};
constexpr auto chooseSoundFirst = "Choose a sound first.";

/// Where the order has the same patterns, as close to a place as possible.
std::optional<int> placeOf(const std::vector<Column>& order, const Column& column, int near)
{
    std::optional<int> nearest;
    for (int place = 0; place < static_cast<int>(order.size()); ++place)
        if (order[static_cast<std::size_t>(place)] == column)
            if (!nearest || std::abs(place - near) < std::abs(*nearest - near))
                nearest = place;
    return nearest;
}

/// The same place under its new number. When it is gone, the number stays as it is.
int afterEdit(int place, const std::vector<Column>& before, const std::vector<Column>& after)
{
    const auto identity = identityAt(before, place);
    return identity ? findPlace(after, *identity).value_or(place) : place;
}

/// Whether the block has slots in this row when its top left is here.
bool coversRow(const SideBlock& block, SlotPosition topLeft, int row)
{
    const int tracks = std::visit([](const auto& each) { return each.tracks; }, block);
    return rowOf(topLeft.track) <= row && row <= rowOf(topLeft.track + tracks - 1);
}

/// Null when the pattern has gone.
Slot* findSlot(Song& song, const Identity& pattern, SlotPosition position)
{
    const auto found = std::ranges::find(song.patterns, pattern, &Pattern::identity);
    return found == song.patterns.end() ? nullptr : &found->at(inPattern(position));
}

/// Null also when the slot holds something else.
Note* findNote(Song& song, const Identity& pattern, SlotPosition position)
{
    return std::get_if<Note>(findSlot(song, pattern, position)); // Which takes null as well.
}

/// False when all that it writes is there already.
bool wouldChange(const Song& song, const Command& command)
{
    Song after = song;
    return command.change(after) && after != song;
}

/// Whether a held chord can go on from one to the other. They may differ only in what is named here, so anything else
/// that a song has, now or later, ends the chord.
bool haveSameNotes(const Song& before, Song after)
{
    after.effectPresets = before.effectPresets;
    if (!haveSameIdentities(before, after)) // Another sound can stand under the same number.
        return false;
    after.name = before.name;
    after.author = before.author;
    after.comment = before.comment;
    after.tempo = before.tempo;
    after.shuffle = before.shuffle;
    after.tracks = before.tracks;
    after.trackGroups = before.trackGroups;
    after.effects = before.effects;
    after.effectGoals = before.effectGoals;
    after.effectsTurnedAround = before.effectsTurnedAround;
    after.masterEffects = before.masterEffects;
    after.masterVolume = before.masterVolume;
    for (std::size_t index = 0; index < after.instruments.size(); ++index) {
        after.instruments[index].controls = before.instruments[index].controls;
        after.instruments[index].otherOscillators = before.instruments[index].otherOscillators;
        after.instruments[index].isDrum = before.instruments[index].isDrum;
        after.instruments[index].colour = before.instruments[index].colour;
    }
    return after == before;
}

/// A change in a column is one of notes, also when all that it writes is there already.
bool touchesNotes(const Song& song, const Command& command)
{
    if (command.place)
        return true;
    Song after = song;
    return !command.change(after) || !haveSameNotes(song, std::move(after));
}

/// Whether Undo or Redo brought this column into the order, or a pattern into the column.
bool hasSomethingBack(const Column& column, const std::vector<Column>& before)
{
    const auto then = std::ranges::find(before, column.identity, &Column::identity);
    if (then == before.end())
        return true;
    for (std::size_t row = 0; row < column.patterns.size(); ++row)
        if (column.patterns[row] && column.patterns[row] != then->patterns[row])
            return true;
    return false;
}

/// Where the screen has to go to show what came back. Nowhere when the column on screen has changed itself.
std::optional<int> placeThatCameBack(const std::vector<Column>& before, const std::vector<Column>& after, int onScreen)
{
    const Column& shown = after.at(static_cast<std::size_t>(onScreen));
    const auto shownBefore = std::ranges::find(before, shown.identity, &Column::identity);
    if (shownBefore == before.end() || *shownBefore != shown)
        return std::nullopt;
    for (std::size_t place = 0; place < after.size(); ++place)
        if (hasSomethingBack(after[place], before))
            return static_cast<int>(place);
    return std::nullopt;
}

/// Notes after a pattern break never play, and MUTE or SOLO can silence their track.
bool hasAudibleNotesOf(InstrumentNumber instrument, const Song& song, const Column& column)
{
    const SlotGrid grid = slotsOf(song, column);
    const auto silent = silentTracks(song);
    const auto playsIt = [instrument](const Slot& slot) {
        const Note* note = std::get_if<Note>(&slot);
        return note && note->instrument == instrument;
    };
    for (std::size_t track = 0; track < grid.slots.size(); ++track)
        if (!silent[track] && std::ranges::any_of(grid.slots[track] | std::views::take(playedStepCount(grid)), playsIt))
            return true;
    return false;
}

Error soundDoesNotStop()
{
    return {ErrorKind::refused, "The sound is not responding right now, so the song was not opened. Try again."};
}

} // namespace

Workspace::Workspace(Editor& editorToUse, LiveEngine& engineToUse, HeardPlayhead& heardToUse,
                     juce::ChangeBroadcaster& heardChangesToFollow, juce::ChangeBroadcaster& songChangesToFollow,
                     const Toggles& togglesToUse)
    : editor(editorToUse),
      engine(engineToUse),
      heard(heardToUse),
      heardChanges(heardChangesToFollow),
      songChanges(songChangesToFollow),
      toggles(togglesToUse),
      heardControls(engineToUse),
      held(engineToUse),
      toldPlayhead(startOfSong(editor.song()))
{
    knownOrder = editor.song().order;
    heardControls.followSong(editor.snapshot());
    waitAt(startOfSong(editor.song()));
    heardChanges.addChangeListener(this);
    songChanges.addChangeListener(this);
}

Workspace::~Workspace()
{
    songChanges.removeChangeListener(this);
    heardChanges.removeChangeListener(this);
}

/// A place in the order stays the same place after an edit. So when its column is removed, the next one moves up into
/// view, or the one before it at the end of the song.
int Workspace::shownPlace() const
{
    return std::clamp(shown, 0, static_cast<int>(editor.song().order.size()) - 1);
}

const Column& Workspace::shownColumn() const
{
    return editor.song().order.at(static_cast<std::size_t>(shownPlace()));
}

const Slot& Workspace::shownSlot(SlotPosition position) const
{
    return slotAt(editor.song(), shownColumn(), position);
}

ShownPatterns Workspace::shownPatterns() const
{
    const Column& column = shownColumn();
    ShownPatterns now{.column = column.identity, .patterns = {}};
    for (std::size_t row = 0; row < now.patterns.size(); ++row)
        if (const auto& id = column.patterns[row])
            now.patterns[row] = editor.song().findPattern(*id)->identity;
    return now;
}

void Workspace::showPlace(int place)
{
    showPlace(place, std::nullopt);
}

void Workspace::showPlace(int place, std::optional<Identity> heldLoop, MoveBy by)
{
    followedInHistory.reset(); // The person looked at a column or slot.
    const auto column = identityAt(editor.song().order, place);
    if (!column)
        return;
    if (turnedTo != column)
        turnedTo.reset();
    const bool changedLoop = std::exchange(loopBeforeCopy, heldLoop) != heldLoop;
    if (shownPlace() != place) {
        const bool endsHalfDone = forgetHalfDone();
        shown = place;
        if (isArmed() && by == MoveBy::hand)
            armingChanged();
        heldColumn.reset();
        followSongInBackground();
        sendPlayOptions();
        const bool isOtherNote = followNote();
        listeners.call([](Listener& listener) { listener.shownPlaceChanged(); });
        if (isArmed() || endsHalfDone || isOtherNote)
            tellModeChanged();
    } else if (changedLoop) {
        sendPlayOptions();
        tellModeChanged();
    }
}

void Workspace::showPlaceKeepingFollow(int place)
{
    const auto follow = followedInHistory;
    showPlace(place, loopBeforeCopy);
    followedInHistory = follow;
}

std::optional<OrderSlot> Workspace::selectedSlot() const
{
    return chosenRow ? std::optional(OrderSlot{shownPlace(), *chosenRow}) : std::nullopt;
}

void Workspace::selectInOrder(int place, std::optional<int> row)
{
    select(place, row, OrderSelection::browse, groupWasChosenLast, loopBeforeCopy);
    holdsCopy = holdsCopy && row && shownColumn().at(*row); // Without the copy, it is an empty slot like any other.
}

void Workspace::selectDropped(OrderSlot slot)
{
    holdsCopy = false;
    select(slot.place, slot.row, OrderSelection::placement, groupWasChosenLast, loopBeforeCopy);
}

void Workspace::selectNew(int place, std::optional<int> row)
{
    holdsCopy = false;
    select(place, row, OrderSelection::placement, groupWasChosenLast && isInGroup(place));
}

void Workspace::selectRightClickCopy(OrderSlot slot, OrderSlot source)
{
    const juce::ScopedValueSetter<CopyStep> forTheStrip{stepNow, CopyStep::place};
    const int choiceBefore = choice;
    selectCopy(slot);
    const Column& from = editor.song().order[static_cast<std::size_t>(source.place)];
    if (const auto step = editor.undoStepNumber())
        placedPatterns.push_back({*step, source, slot, from.identity, from.at(source.row).value(),
                                  shownColumn().at(slot.row).value(), choiceBefore, choice});
    std::erase_if(placedPatterns, [this](const PlacedPattern& copy) { return !editor.holdsStep(copy.step); });
}

bool Workspace::takeOutCopy(const Command& command, HeldSlider slider)
{
    const auto isSelected = [this](const PlacedPattern& copy) {
        return chosenRow && choice == copy.choiceAfter && shownColumn().at(*chosenRow) == copy.copiedPattern;
    };
    const auto copied = std::ranges::find_if(placedPatterns, isSelected);
    if (copied == placedPatterns.end())
        return false;
    PlacedPattern taken = *copied;
    const auto& order = editor.song().order;
    const auto place = findPlace(order, taken.sourceColumn);
    if (!place || order[static_cast<std::size_t>(*place)].at(taken.source.row) != taken.sourcePattern)
        return false;
    taken.copy = *selectedSlot();
    const juce::ScopedValueSetter<CopyStep> forTheStrip{stepNow, CopyStep::takeBack};
    const WholeAction whole{*this};
    if (!change(command, slider))
        return false;
    taken.step = editor.undoStepNumber().value_or(taken.step); // While recording, there can be nothing to undo now.
    taken.source.place = findPlace(editor.song().order, taken.sourceColumn).value(); // One column less, perhaps
    taken.isTakenOut = true;
    placedPatterns.push_back(taken);
    selectSourceOrCopy(taken.step);
    return true;
}

void Workspace::selectCopy(OrderSlot slot)
{
    const auto loop = playing ? loopedPlaces() : std::nullopt;
    const auto heldLoop = loop ? identityAt(editor.song().order, loop->first) : std::nullopt;
    select(slot.place, slot.row, OrderSelection::placement, groupWasChosenLast, heldLoop);
    holdScreen(playing, true);
}

void Workspace::selectByTap(int place, std::optional<int> row)
{
    turnedTo.reset();
    selectAndHold(place, row);
    sendPlayOptions();
}

void Workspace::selectAndHold(int place, std::optional<int> row)
{
    select(place, row, OrderSelection::browse, isInGroup(place));
    const bool isEmptySlot = chosenRow && !shownColumn().at(*chosenRow);
    holdScreen(playing && isEmptySlot, false);
}

void Workspace::holdScreen(bool isHeld, bool atCopy)
{
    heldColumn = isHeld ? std::optional(shownColumn().identity) : std::nullopt;
    holdsCopy = atCopy;
}

/// While Loop plays on elsewhere, loopBeforeCopy holds the screen, and the strip goes along with the loop.
bool Workspace::staysAtSlot() const
{
    return !loopBeforeCopy && heldColumn == shownColumn().identity && chosenRow &&
           (holdsCopy || !shownColumn().at(*chosenRow));
}

/// Everything is set before the first listener hears of it.
void Workspace::select(int place, std::optional<int> row, OrderSelection cause, bool isGroupChosen,
                       std::optional<Identity> heldLoop)
{
    if (!identityAt(editor.song().order, place))
        return;
    const WholeAction whole{*this};
    closeChord();
    const bool isOtherColumn = shownPlace() != place;
    const bool isOtherRow = chosenRow != row;
    const bool endsHalfDone = (isOtherColumn || isOtherRow) && forgetHalfDone();
    if (isOtherColumn || isOtherRow)
        choice = ++latestChoice;
    chosenRow = row;
    const bool isOtherChoice = std::exchange(groupWasChosenLast, isGroupChosen) != isGroupChosen;
    showPlace(place, heldLoop);
    if (row) {
        const auto inThatRow = [row = *row](SlotPosition before) {
            return SlotPosition{row * tracksInPattern + inPattern(before).track, before.step};
        };
        for (auto& clip : clipboards)
            if (clip && clip->from && !coversRow(clip->block, *clip->from, *row))
                clip->from = inThatRow(*clip->from);
        if (cause == OrderSelection::placement && rowOf(cursorPosition.track) != *row) {
            const auto there = inThatRow(cursorPosition);
            carryCursorTo(there, SlotRect::single(there));
        }
    }
    if (isOtherRow || isOtherChoice || endsHalfDone)
        tellModeChanged();
}

bool Workspace::isInGroup(int place) const
{
    const auto selected = group();
    return selected && contains(*selected, place);
}

void Workspace::goTo(int place, std::optional<int> row)
{
    if (!identityAt(editor.song().order, place))
        return;
    turnedTo.reset();
    selectToGoThere(place, row);
    if (playing)
        jump(place, [&] { return engine.jumpToPlace(place); });
}

void Workspace::selectToGoThere(int place, std::optional<int> row)
{
    const bool leavesGroup = group() && !isInGroup(place);
    // selectAndHold() would tell listeners of the same change that setGroup() tells them of below.
    if (leavesGroup)
        groupWasChosenLast = false;
    selectAndHold(place, row);
    if (leavesGroup)
        setGroup(std::nullopt);
}

void Workspace::turnTo(int place)
{
    const auto column = identityAt(editor.song().order, place);
    if (!column)
        return;
    if (playing)
        turnedTo = column;
    selectToGoThere(place, chosenRow);
    if (!playing)
        return;
    sendPlayOptions();
    keepTurning();
}

void Workspace::keepTurning()
{
    if (!turnedTo)
        return;
    lastTurn = juce::Time::getMillisecondCounter();
    wheelRests.startTimer(millisecondsUntilTurnEnds);
}

void Workspace::goWhereWheelRests()
{
    // A JUCE timer can come up to 100 ms early, because it also counts what passed before it began.
    const auto rested = static_cast<int>(juce::Time::getMillisecondCounter() - lastTurn);
    if (rested < millisecondsUntilTurnEnds && turnedTo)
        return wheelRests.startTimer(millisecondsUntilTurnEnds - rested);
    goWhereWheelIs();
}

void Workspace::goWhereWheelIs()
{
    wheelRests.stopTimer();
    if (const auto place = turnedTo ? findPlace(editor.song().order, *turnedTo) : std::nullopt; place && playing)
        jump(place, [&] { return engine.jumpToPlace(*place); });
    turnedTo.reset();
    sendPlayOptions();
}

/// The end of a column is decided on the sound thread, so it has to know beforehand where the wheel is. A column that
/// cannot play, such as one with a break on step 1, would end the music, so the one that plays comes once more.
PlaceRange Workspace::nextWhileWheelTurns() const
{
    const int place = shownPlace();
    const int next = canPlay(editor.song(), {place, 0}) ? place : playhead().place.value_or(place);
    return {next, next};
}

std::optional<PlaceRange> Workspace::group() const
{
    const auto& order = editor.song().order;
    if (!selectedGroup || areSamePlaces(knownOrder, order))
        return selectedGroup;
    return groupAfterEdit(*selectedGroup, knownOrder, order);
}

std::optional<PlaceRange> Workspace::groupToDelete() const
{
    if (!groupWasChosenLast)
        return std::nullopt;
    return group();
}

void Workspace::setGroup(std::optional<PlaceRange> places)
{
    followedInHistory.reset();
    const auto& order = editor.song().order;
    if (places && (places->first < 0 || places->last < places->first || places->last >= std::ssize(order)))
        return;
    const bool endsHalfDone = forgetHalfDone();
    followSong();
    earlierGroups.clear();
    groupWasChosenLast = places && (groupWasChosenLast || !selectedGroup);
    if (selectedGroup != places)
        loopBeforeCopy.reset();
    const bool changesGroup = selectedGroup != places;
    replaceGroup(places);
    if (endsHalfDone && !changesGroup)
        tellModeChanged();
}

void Workspace::correctGroup(const PlaceRange& places)
{
    if (group() && places.first >= 0 && places.first <= places.last && places.last < std::ssize(editor.song().order))
        replaceGroup(places);
}

void Workspace::replaceGroup(std::optional<PlaceRange> places)
{
    if (std::exchange(selectedGroup, places) == places)
        return;
    sendPlayOptions();
    tellModeChanged();
}

Status Workspace::openSong(Song song, std::optional<int> selectedRow)
{
    // Both before the song is replaced: a damaged song must not end playback, and a new one must not play.
    if (const auto problem = findProblem(song))
        return Error{ErrorKind::refused, *problem};
    constexpr bool otherGoesOn = true;
    if (!stopPlaying(otherGoesOn))
        return soundDoesNotStop();
    const WholeAction whole{*this};
    endSteps();
    if (Status opened = editor.open(std::move(song)); !opened)
        return opened;
    ++timesSongChanged;
    heardControls.forget();
    held.letGoOfAll();
    listeners.call([](Listener& listener) { listener.letGoOfKeys(); });
    padTarget.reset();
    listeners.call([](Listener& listener) { listener.letGoOfSong(); });
    followedInHistory.reset();
    setGroup(std::nullopt);
    turnOver(PatternSide::notes);
    playNextKeyWith(InstrumentNumber{1});
    forgetPlaceOfCopy(); // Paste begins at the cursor of this song, and not in a row that nobody has chosen in it.
    carryCursorTo({}, SlotRect::single({}));
    movedSelections.clear();
    selectInOrder(0, selectedRow);
    backToStart();
    return Done{};
}

void Workspace::swapSong(SongAside& other)
{
    const WholeAction whole{*this};
    recordOn = false;
    endTakeAtOnce();
    endWhatHandsDo();
    goWhereWheelIs();
    followSong(); // The message about its last edit would come too late.
    followedInHistory.reset();
    lastErasure.reset();

    const auto now = heard.heard();
    const bool comesToScreen = hasEnteredColumn || now.command < jumpCommand || now.isJumpWaiting;
    hasEnteredColumn = watchesPlayback() || comesToScreen;
    const int step = playhead().step;
    const bool otherPlays = goesOnInBackground();
    std::swap(static_cast<PlaybackOfSong&>(*this), background);
    std::swap(static_cast<StateOfSong&>(*this), other.state);
    engine.changeSongs();
    heard.changeSongs();
    held.changeSongs();
    editor.swapSong(other.edited);
    ++timesSongChanged;
    comeBack(otherPlays);
    heardControls.changeSongs(editor.snapshot(), playing);
    waitingPlayhead.step = step;
    for (auto& clip : clipboards)
        if (clip)
            clip->wasOtherSongInView = true;

    padTarget.reset();
    listeners.call([](Listener& listener) { listener.letGoOfSong(); });
    listeners.call([](Listener& listener) { listener.otherSongInView(); });
    playNextKeyWith(currentInstrument); // That of this song.
    followTrackOfCursor();
    followPlayback();
    listeners.call([](Listener& listener) { listener.shownPlaceChanged(); });
    listeners.call([](Listener& listener) { listener.selectionChanged(); });
    tellModeChanged();
}

Status Workspace::openAside(SongAside& other, Song song, std::optional<int> selectedRow)
{
    if (const auto problem = findProblem(song))
        return Error{ErrorKind::refused, *problem};
    if (goesOnInBackground() && !engine.stopInBackground())
        return soundDoesNotStop();
    background.playing = false; // At once, because what is still heard is not the new song.
    other = SongAside{std::move(song), selectedRow};
    followPlayback();
    return Done{};
}

/// Catches up with what the song has done in the background.
void Workspace::comeBack(bool stillPlays)
{
    const auto now = heard.heard();
    if (!stillPlays)
        loopBeforeCopy.reset(); // Also when a Stop in the other song has ended this one.
    if (playing && !stillPlays) {
        playing = false;
        waitAt({placeOfTag(editor.song().order, now.column), now.position.step});
    }
    if (isPlayHeard())
        followed = now.column; // Or this would look as if playback had just come to it.
    hasEnteredColumn = hasEnteredColumn && playing;
}

/// As if every key, slider and finger had gone up.
void Workspace::endWhatHandsDo()
{
    dropCarried();
    holdTogether();
    listeners.call([](Listener& listener) { listener.letGoOfKeys(); });
    finishChord();
    held.letGoOfAll();
    hold(nullptr);
    forgetHalfDone();
    if (isArmed())
        armingChanged();
    soundInNote.reset();
    forgetTriedChange(); // Or it would still be heard while the song plays in the background.
}

SideSlot Workspace::shownContents(SlotPosition position) const
{
    return slotOn(sideInView, editor.song(), shownColumn(), position);
}

void Workspace::showSide(PatternSide side)
{
    followedInHistory.reset();
    if (side == sideInView || isDragging())
        return;
    dropCarried();
    holdTogether();
    finishChord();
    turnOver(side);
}

void Workspace::turnOver(PatternSide side)
{
    if (side == sideInView)
        return; // Such as after Undo of a velocity, and the chord that is held goes on.
    holdTogether(); // Keys that wait belong to the side on which they came.
    closeChord();
    sideInView = side;
    if (writing)
        armingChanged();
    beginOrEndTake();
    lastErasure.reset();
    takeInstrumentOfFront();
    followNote();
    tellModeChanged();
}

void Workspace::putAutomationNote(SlotPosition position)
{
    if (!showsBack() || !isInGrid(position))
        return;
    if (std::holds_alternative<Empty>(shownContents(position)) &&
        !change(setAutomationNote(shownPlace(), position, {})))
        return;
    select(SlotRect::single(position));
}

/// Null when it is not on screen any more.
const AutomationNote* Workspace::find(const AutomationNoteAt& wanted) const
{
    const auto& patterns = editor.song().patterns;
    const auto pattern = std::ranges::find(patterns, wanted.pattern, &Pattern::identity);
    if (pattern == patterns.end())
        return nullptr;
    const auto note = pattern->automation.find(inPattern(wanted.slot));
    return note == pattern->automation.end() ? nullptr : &note->second;
}

/// Nothing when several slots are selected.
std::optional<AutomationNoteAt> Workspace::selectedAutomationNote() const
{
    if (!showsBack() || selectedSlots != SlotRect::single(cursorPosition))
        return std::nullopt;
    return automationAt({shownPlace(), cursorPosition.step});
}

PlayPosition Workspace::automationPosition() const
{
    if (isArmed() && playing && recordOn)
        return playhead();
    return {shownPlace(), cursorPosition.step};
}

std::optional<AutomationNoteAt> Workspace::automationAt(PlayPosition position) const
{
    if (!position.place)
        return std::nullopt;
    const auto& column = editor.song().order.at(*position.place);
    const auto id = column.at(rowOf(cursorPosition.track));
    if (!id)
        return std::nullopt;
    const auto* pattern = editor.song().findPattern(*id);
    const SlotPosition slot{cursorPosition.track, position.step};
    if (!pattern->automation.contains(inPattern(slot)))
        return std::nullopt;
    return AutomationNoteAt{slot, pattern->identity};
}

/// While the song plays, a selected note is not what is heard, so the controls show it only when it is armed.
std::optional<AutomationNoteAt> Workspace::noteOnControls() const
{
    if (isArmed())
        return automationAt(automationPosition());
    return playing ? std::nullopt : selectedAutomationNote();
}

void Workspace::controlsChanged()
{
    // A graph drag keeps its target as the cursor follows the point to another note.
    if (heldSlider != draggedGraph)
        hold(nullptr);
    songChanges.sendChangeMessage(); // Every control that shows the song listens to this.
}

void Workspace::armingChanged()
{
    sweepStarts.clear();
    ++timesArmed;
    if (!playing)
        sendSong(); // The keys sound as the armed note has it.
    controlsChanged();
}

/// After anything that can put another note on the controls or take it away. Returns whether that has happened, or
/// whether another instrument is open now. Then the listeners still have to hear of it.
bool Workspace::followNote()
{
    if (openedNote != selectedAutomationNote())
        openedNote.reset();
    bool isOther = followTrackOfCursor();
    isOther = followVelocity() || isOther;
    const auto now = noteOnControls();
    if (std::exchange(toldNote, now) != now) {
        soundInNote.reset();
        if (isArmed())
            songChanges.sendChangeMessage(); // The same gesture can write several notes.
        else
            controlsChanged();
        isOther = true;
    }
    if (now && !isArmed() && !openedNote) {
        openedNote = now;
        isOther = openInstrumentInNote() || isOther;
    }
    return isOther;
}

/// For another tap on a note that is selected already, because somebody can have opened another instrument since.
void Workspace::goToInstrumentOfNote()
{
    openedNote.reset();
    if (followNote())
        tellModeChanged();
}

/// The first one in the list of the note, unless the note changes the one that is open. Returns whether it is another
/// one now.
bool Workspace::openInstrumentInNote()
{
    std::optional<InstrumentNumber> first;
    for (const auto& [text, value] : settingsWithNote().changes) {
        const auto name = ControlName::from(text);
        if (!name || name->owner != ControlName::Owner::instrument)
            continue;
        const InstrumentNumber changed{name->number};
        if (changed == currentInstrument)
            return false;
        first = first ? std::min(*first, changed) : changed;
    }
    if (!first || isInstrumentKept())
        return false;
    if (!instrumentOfFront)
        instrumentOfFront = currentInstrument;
    playNextKeyWith(*first);
    return true;
}

/// Or new notes would get an instrument that nobody has chosen. Whoever draws a wave or types a name for the one that is
/// open has chosen it.
void Workspace::takeInstrumentOfFront()
{
    const auto before = std::exchange(instrumentOfFront, std::nullopt);
    if (!before || isInstrumentKept())
        return;
    playNextKeyWith(*before);
}

/// By the numbers that the controls have in this song.
const Workspace::SettingsWithNote& Workspace::settingsWithNote() const
{
    const auto at = noteOnControls();
    const auto now = editor.snapshot();
    if (shownSettings.from == now && shownSettings.note == at)
        return shownSettings;
    shownSettings = {.from = now, .shown = now, .note = at, .changes = {}};
    const AutomationNote* note = at ? find(*at) : nullptr;
    if (!note || note->changes.empty())
        return shownSettings;
    auto withChanges = std::make_shared<Song>(*now);
    for (const auto& [text, value] : note->changes) {
        const auto stored = ControlName::from(text);
        if (!stored)
            continue;
        const ControlName name = stored->inRow(rowOf(at->slot.track));
        if (setControl(name, value).change(*withChanges).ok()) // Else it does nothing in the song either.
            shownSettings.changes.insert_or_assign(name.text(), value);
    }
    shownSettings.shown = std::move(withChanges);
    return shownSettings;
}

const Song& Workspace::songWithNote() const
{
    return noteOnControls() ? *settingsWithNote().shown : editor.song();
}

const Song& Workspace::songOnControls() const
{
    return noteOnControls() ? songWithNote() : songAsHeard();
}

const Song& Workspace::songAsHeard() const
{
    const Song* asHeard = heardControls.over(editor.snapshot());
    return asHeard ? *asHeard : editor.song();
}

void Workspace::refreshHeardControls(HeardPlayhead::Clock::time_point now)
{
    const bool haveMoved = heardControls.update({.instrument = currentInstrument,
                                                 .isPlaying = playing,
                                                 .playCommand = playCommand,
                                                 .now = now,
                                                 .delaySeconds = heard.delaySeconds(),
                                                 .isCovered = armedSlot().has_value()});
    if (haveMoved)
        listeners.call([](Listener& listener) { listener.heardControlsMoved(); });
}

bool Workspace::moveControl(const ControlName& control, const ControlValue& value, HeldSlider slider)
{
    if (isArmed() && !ControlName::from(control.text()))
        return !refusesWhileArmed();
    if (!isInControlTable(control, value)) {
        say("This control cannot be set to that.");
        return false;
    }
    if (isArmed()) {
        const auto target = automationPosition();
        if (!target.place) {
            say("The playing column is no longer in the song.");
            return false;
        }
        const SlotPosition slot{cursorPosition.track, target.step};
        auto write = setInAutomationNote(*target.place, slot, control, value);
        const bool sweeping = slider && playing && recordOn && std::holds_alternative<double>(value);
        const auto name = control.text();
        const auto first = sweepStarts.find(name);
        const bool glide = sweeping && isHeld(slider) && first != sweepStarts.end() && first->second != target;
        const auto at = automationAt(target);
        const auto* note = at ? find(*at) : nullptr;
        if (!note || (sweeping && note->glide != glide && canSetSweepGlide(*note, control, rowOf(slot.track)))) {
            const auto prepare = note ? setGlideOfAutomation(*target.place, SlotRect::single(slot), glide)
                                      : setAutomationNote(*target.place, slot, {.changes = {}, .glide = glide});
            write.change = [prepare, set = std::move(write.change)](Song& song) {
                const auto ready = prepare.change(song);
                return ready ? set(song) : ready;
            };
        }
        const bool written = change(write, slider);
        if (written && playing && !engine.hearWrite(control.inRow(rowOf(slot.track)), value, slider && isHeld(slider)))
            sayEngineIsBehind();
        if (written && sweeping && isHeld(slider))
            sweepStarts.try_emplace(name, target);
        return written;
    }
    if (valueInNote(control))
        return change(setInAutomationNote(shownPlace(), cursorPosition, control, value), slider);
    const auto before = editor.snapshot();
    const bool isDone = change(setControl(control, value), slider);
    if (isDone && editor.snapshot() == before)
        keepByHand(control);
    return isDone;
}

void Workspace::keepByHand(const ControlName& control)
{
    if (!playing)
        return;
    engine.keepByHand(control);
    heardControls.changedByHand(control);
}

std::optional<ControlValue> Workspace::valueInNote(const ControlName& control) const
{
    const ControlChanges& changes = settingsWithNote().changes;
    const auto found = changes.find(control.text());
    return found == changes.end() ? std::nullopt : std::optional(found->second);
}

std::optional<AutomationInput> Workspace::noteFor(const ControlName& control) const
{
    if (isArmed())
        return ArmedInput{cursorPosition, playing && recordOn, historySteps()};
    return valueInNote(control) ? noteOnControls() : std::nullopt;
}

bool Workspace::takeOutOfNote(const ControlName& control, HeldSlider slider)
{
    return takeOutOfNote(std::vector{control}, slider);
}

bool Workspace::takeOutOfNote(const std::vector<ControlName>& controls, HeldSlider slider)
{
    if (std::ranges::none_of(controls, [this](const auto& control) { return valueInNote(control).has_value(); }))
        return false;
    change(takeOutOfAutomationNote(*automationPosition().place, noteOnControls()->slot, controls), slider);
    return true;
}

void Workspace::takeOutOfNoteAtCursor(const ControlName& control)
{
    if (showsBack())
        change(takeOutOfAutomationNote(shownPlace(), cursorPosition, control));
}

bool Workspace::refusesWhileArmed()
{
    if (!isArmed())
        return false;
    say("An automation note cannot change this. Switch Write off first.");
    return true;
}

bool Workspace::refusesInNote(const ControlName& control)
{
    if (refusesWhileArmed())
        return true;
    if (!noteFor(control))
        return false;
    say("An automation note cannot change this. Select another slot first.");
    return true;
}

void Workspace::tapSlot(SlotPosition position, bool isPlain)
{
    followedInHistory.reset();
    closeChord();
    const auto isOneOfSeveral = selectedSlots.contains(position) && selectedNotes() > 1;
    const SlotRect slot = SlotRect::single(position);
    const bool isSelectedAgain = selectedSlots == slot;
    placeCursor({slot.track, slot.step}, slot);
    if (isSelectedAgain)
        goToInstrumentOfNote();
    showVelocityOf(noteAtCursor());
    if (toggles.isOn(Toggle::tapSwitchesInstrument) && !showsBack() && isPlain && !isOneOfSeveral && !isInstrumentKept())
        switchToInstrumentAt(cursorPosition);
    if (toggles.isOn(Toggle::tapMovesPlayhead))
        movePlayheadTo(cursorPosition.step);
}

bool Workspace::isInstrumentKept()
{
    bool isKept = false;
    listeners.call([&](const Listener& listener) { isKept = isKept || listener.keepsInstrument(); });
    return isKept;
}

/// The instrument of the note in this slot, or of the note that a stop here ends. A number that the song does not have
/// changes nothing.
void Workspace::switchToInstrumentAt(SlotPosition position)
{
    const auto instrument = instrumentAt(position);
    if (instrument && editor.song().findInstrument(*instrument))
        setInstrument(*instrument);
}

std::optional<InstrumentNumber> Workspace::instrumentAt(SlotPosition position) const
{
    if (const auto note = noteAt(position))
        return note->instrument;
    const auto lines = grid::stopLines(shownSlots());
    const auto line = std::ranges::find(lines, position, &grid::StopLine::to);
    return line == lines.end() ? std::nullopt : std::optional(line->instrument);
}

void Workspace::select(const SlotRect& rect)
{
    followedInHistory.reset();
    if (!isInGrid(rect))
        return;
    closeChord();
    placeCursor({rect.track, rect.step}, rect);
    showVelocityOfNoteAtCursor();
}

namespace {

CellSelection rectangle(const SlotRect& slots)
{
    return CellSelection{{slots.step, slots.track, slots.steps, slots.tracks}};
}

SlotRect slotsIn(const CellSelection& cells)
{
    const auto box = cells.bounds();
    SlotRect area{box.getY(), box.getX(), box.getHeight(), box.getWidth()};
    if (!cells.hasGaps())
        return area;
    for (int track = 0; track < area.tracks; ++track)
        for (int step = 0; step < area.steps; ++step)
            if (!cells.contains(area.step + step, area.track + track))
                area.holes.set(indexInBlock(track, step));
    return area;
}

} // namespace

SlotRect Workspace::editSlots() const
{
    return slotsIn(cells);
}

void Workspace::placeSelection(SlotPosition cursor, const CellSelection& selection)
{
    const auto box = selection.activeBox();
    forgetPlaceOfCopy();
    carryCursorTo(cursor, {box.getY(), box.getX(), box.getHeight(), box.getWidth()}, MoveBy::hand, &selection);
}

void Workspace::selectCells(const CellSelection& selection)
{
    const auto box = selection.activeBox();
    followedInHistory.reset();
    closeChord();
    placeSelection({box.getY(), box.getX()}, selection);
    showVelocityOfNoteAtCursor();
}

void Workspace::selectWriteTrack(int track)
{
    const SlotPosition target{track, cursorPosition.step};
    if (!isInGrid(target))
        return;
    followedInHistory.reset();
    closeChord();
    forgetPlaceOfCopy();
    carryCursorTo(target, SlotRect::single(target));
    showVelocityOfNoteAtCursor();
}

void Workspace::selectTrack()
{
    followedInHistory.reset();
    closeChord();
    placeCursor(cursorPosition, SlotRect::wholeTrack(cursorPosition.track));
}

void Workspace::selectAll()
{
    followedInHistory.reset();
    closeChord();
    placeCursor(cursorPosition, SlotRect::wholeGrid());
}

void Workspace::hearSlot(SlotPosition position)
{
    if (toggles.isOn(Toggle::hearTappedNote) && !showsBack())
        soundSlot(position);
    else
        letGoOfNotes();
}

void Workspace::soundSlot(SlotPosition position)
{
    held.letGo(std::exchange(slotPress, holdNotes(SlotRect::single(position))));
}

void Workspace::tryPitches(const std::vector<NotePitch>& notes, const std::optional<Note>& insteadOfStop)
{
    letGoOfNotes();
    const auto patterns = shownPatterns().patterns;
    std::vector<TriedPitch> tried;
    for (const auto& [position, pitch] : notes)
        if (const auto& pattern = patterns.at(static_cast<std::size_t>(rowOf(position.track))))
            tried.push_back({*pattern, position, pitch, insteadOfStop});
    if (tried.empty() || tried.front().slot != notes.front().slot)
        return;
    triedChange = [tried = std::move(tried)](Song& song) {
        for (const auto& each : tried) {
            if (Note* note = noteToTry(song, each))
                note->pitch = each.pitch;
            else if (&each == &tried.front())
                return false;
        }
        return true;
    };
    playTriedChange();
    const auto& [position, pitch] = notes.front();
    const auto isStop = std::holds_alternative<Stop>(shownSlot(position));
    auto note = !insteadOfStop ? noteAt(position) : isStop ? insteadOfStop : std::nullopt;
    if (note) {
        note->pitch = pitch;
        slotPress = held.newPress();
        held.sound(slotPress, position.track, *note, layerBesideSong());
    }
}

/// Null when there is nothing left in the slot that the drag would change.
Note* Workspace::noteToTry(Song& song, const TriedPitch& tried)
{
    if (!tried.insteadOfStop)
        return findNote(song, tried.pattern, tried.slot);
    Slot* slot = findSlot(song, tried.pattern, tried.slot);
    return slot && std::holds_alternative<Stop>(*slot) ? &slot->emplace<Note>(*tried.insteadOfStop) : nullptr;
}

void Workspace::tryErasing(const SlotRect& slots)
{
    const auto pattern = shownPatterns().patterns.at(static_cast<std::size_t>(rowOf(slots.track)));
    if (!pattern)
        return;
    triedChange = [pattern = *pattern, slots, isBack = showsBack()](Song& song) {
        const auto found = std::ranges::find(song.patterns, pattern, &Pattern::identity);
        for (int step = slots.step; found != song.patterns.end() && step < slots.step + slots.steps; ++step) {
            const SlotPosition slot = inPattern({slots.track, step});
            if (isBack)
                found->automation.erase(slot);
            else
                found->at(slot) = Empty{};
        }
        return true;
    };
    playTriedChange();
}

/// Gives the engine a changed copy of the song. Only the engine gets it, so undo and files never see it.
void Workspace::playTriedChange()
{
    if (triedChange || soundInNote || hearsArmedNote())
        sendSong();
}

void Workspace::forgetTriedChange()
{
    if (std::exchange(triedChange, nullptr))
        sendSong();
}

/// The open song, unless something is tried, previewed or armed. An armed note is heard only while nothing plays. A song
/// that plays makes the change by itself, when it gets there.
void Workspace::sendSong()
{
    if (!triedChange && !soundInNote && !hearsArmedNote())
        return engine.setSong(editor.snapshot());
    auto song = std::make_shared<Song>(hearsArmedNote() ? songWithNote() : editor.song());
    if (triedChange)
        triedChange(*song);
    if (soundInNote && static_cast<int>(song->instruments.size()) < InstrumentNumber::highest)
        song->instruments.push_back(*soundInNote);
    engine.setSong(std::move(song));
}

void Workspace::letGoOfNotes()
{
    held.letGo(std::exchange(slotPress, Press::none));
}

void Workspace::soundSlotForABeat(SlotPosition position)
{
    const auto note = showsBack() ? std::nullopt : noteAt(position);
    if (!note) // Such a slot must not take its track from a key that is held.
        return;
    const double step = framesPerStep(editor.song().tempo, millisecondsPerSecond) * (halfSpeed ? 2 : 1);
    const double beat = stepsPerBeat * step;
    held.sound(beatPreviews, position.track, *note, layerBesideSong(), std::chrono::milliseconds(std::lround(beat)),
               false, true); // A copy or a step sounds for its beat, even after a key on its pitch goes up.
}

void Workspace::step(int steps)
{
    const int reached = moveBySteps(steps).step;
    if (!toggles.isOn(Toggle::hearStep) || playing)
        return;
    for (int track = 0; track < trackCount; ++track)
        soundSlotForABeat({track, reached});
}

Press Workspace::pressStep(int steps)
{
    const SlotRect wholeStep{.track = 0, .step = moveBySteps(steps).step, .tracks = trackCount, .steps = 1};
    const bool isHeard = toggles.isOn(Toggle::hearStep) && !playing && !showsBack();
    held.letGo(std::exchange(stepPress, isHeard ? holdNotes(wholeStep) : Press::none));
    return stepPress;
}

/// Moves the cursor, or the second corner while Select waits for it. Returns where that is now.
SlotPosition Workspace::moveBySteps(int steps)
{
    followedInHistory.reset();
    if (isSelecting())
        moveSecondCorner({.steps = steps});
    else
        moveCursorBy(steps);
    return isSelecting() ? openSelection()->to : cursorPosition;
}

Press Workspace::pressNote(const Note& note)
{
    return holdNote(cursorPosition.track, note);
}

std::optional<int> Workspace::trackForPad(PadNumber pad)
{
    if (editor.song().trackLock)
        return pad.value() - 1;
    if (chord && chord->size() == ChordTracks::count && !chord->isWholeHeld())
        beginNextChord({});
    if (chord)
        return chord->trackFor(std::nullopt, heldKeys);
    return heldKeys.trackFor(std::nullopt, cursorPosition.track, Press::none);
}

Press Workspace::pressPad(PadNumber pad, Pitch pitch, const KeyTouch& touch)
{
    const auto instrument = editor.song().padInstrument(pad);
    if (!instrument)
        return Press::none;
    followedInHistory.reset();
    if (chord && !chord->isPads())
        closeChord();
    const auto track = trackForPad(pad);
    if (!track)
        return Press::none;
    const Note note{.pitch = pitch, .instrument = *instrument, .velocity = touch.velocity.value_or(nextVelocity)};
    const WaitingKeys::Key key{.press = held.newPress(), .note = note};
    if (isRecordingKeys()) {
        recordPad(key, *track, touch.when.value_or(keyClock()));
        return key.press;
    }
    if (isWritingKeys()) {
        const WholeAction typing{*this, WholeAction::Kind::typing};
        if (!chord)
            chord.emplace(shownPlace(), cursorPosition, shownSlots());
        collectStepOf(StepOf::chord);
        if (!edit(setSlot(shownPlace(), {*track, cursorPosition.step}, note))) {
            if (chord->isEmpty())
                endChord();
            return Press::none;
        }
        chord->addPad(key.press, note, *track);
    }
    sound(key, *track);
    return key.press;
}

void Workspace::recordPad(const WaitingKeys::Key& key, int track, WaitingKeys::Time when)
{
    // Pads record separate notes even when the previous keyboard chord used Arp.
    if (recorded.isEmpty())
        keysAreArp = false;
    tellTakeOfSteps();
    const bool together = recorded.isAnyHeld() && waitingKeys.isTogetherWithLast(when);
    waitingKeys.pressTime(when);
    const auto start = startAt(when, together);
    if (!editor.song().trackLock && recorded.hasNoteOn(track, start.visit)) {
        const auto taken = [&](int candidate) { return recorded.hasNoteOn(candidate, start.visit); };
        track = heldKeys.trackFor(std::nullopt, cursorPosition.track, Press::none, taken).value_or(track);
    }
    recorded.add(key.press, key.note.pitch, start, cursorPosition.track);
    recorded.placeOnTrack(key.press, track);
    sound(key, track);
    take->wipeOn(recorded.tracksOfChord({}));
    writeRecorded(key, track);
    goOnWiping();
}

Press Workspace::pressKey(Pitch pitch, Press slidFrom, const KeyTouch& touch)
{
    if (chord && chord->isPads())
        closeChord();
    followedInHistory.reset();
    Note note = nextNote(pitch);
    note.velocity = touch.velocity.value_or(note.velocity);
    if (!hasSoundFor(note))
        return slidFrom;
    const auto when = touch.when ? *touch.when : keyClock();
    if (slidFrom != Press::none) {
        if (waitingKeys.waitsWithoutTrack(slidFrom)) {
            if (const auto refused = waitingKeys.take(slidFrom))
                refuse(*refused);
            return Press::none; // A key that was one too many stays silent until its finger goes up.
        }
        holdTogether(); // Or it would not be clear yet which note the finger leaves.
        waitingKeys.pressTime(when);
    }
    if (isRecordingKeys())
        return pressToRecord(note, slidFrom, when);
    WaitingKeys::Key key{.press = held.newPress(), .note = note};
    if (heldKeys.isEmpty())
        decideArp(note);
    if (slidFrom == Press::none) {
        settle({.sameChord = waitingKeys.takeSettled(when)});
        if (needsMoreFingersThanAreDown(pitch)) {
            const auto answer = waitingKeys.takeAllBefore(when);
            settle(answer);
            if (answer.next.empty())
                beginNextChord({});
        }
        const auto track = trackWhileWaiting(pitch);
        key.hasTrack = track.has_value();
        if (waitingKeys.press(key, when, isWritingKeys() ? chord.has_value() : !heldKeys.isEmpty())) {
            constexpr int millisecondsBetweenLooks = 10;
            lastLook = keyClock();
            settleSoon.startTimer(millisecondsBetweenLooks);
            if (keysAreArp)
                soundWaitingInArp(key);
            else if (track)
                sound(key, *track); // At once, whatever it turns out to be.
            return key.press;
        }
    }
    if (isWritingKeys())
        return pressToWrite(key, slidFrom);
    return pressToHear(key, slidFrom) ? key.press : Press::none;
}

/// Returns false when the key is one too many.
bool Workspace::pressToHear(const WaitingKeys::Key& key, Press slidFrom)
{
    if (!key.isDown || heldKeys.trackOf(key.press))
        return true;
    if (keysAreArp) {
        auto others = arpKeys.presses();
        std::erase(others, slidFrom);
        soundInArp(key, slidFrom, others.empty());
        return true;
    }
    const auto track = heldKeys.trackFor(key.note.pitch, cursorPosition.track, slidFrom);
    if (track)
        sound(key, *track);
    return track.has_value();
}

/// Returns the press that the key keeps, or Press::none when it is one too many or cannot be written.
Press Workspace::pressToWrite(const WaitingKeys::Key& key, Press slidFrom)
{
    if (chord && chord->isHeldOnlyBy(slidFrom))
        finishChord(); // A finger that slides alone writes each key on a step of its own.
    const bool movesOn = toggles.isOn(Toggle::moveCursorAfterNote);
    const WholeAction whole{*this, movesOn ? WholeAction::Kind::typing : WholeAction::Kind::other};
    const bool beginsChord = !chord;
    if (beginsChord)
        chord.emplace(shownPlace(), cursorPosition, shownSlots(), keysAreArp);
    WrittenChord next = *chord;
    next.takeVelocitiesFrom(editor.song()); // The slider, Undo or Redo can have changed them.
    std::optional<int> track;
    if (key.isDown)
        track = next.press(key.press, key.note, slidFrom, heldKeys);
    if (!track && (key.isDown || !next.add(key.note))) {
        if (beginsChord)
            endChord();
        return Press::none;
    }
    const Command command = next.command();
    if (openStep != StepOf::slider || wouldChange(editor.song(), command))
        collectStepOf(StepOf::chord);
    if (!edit(command)) {
        if (chord->isEmpty())
            endChord();
        return slidFrom;
    }
    chord = std::move(next);
    if (!movesOn)
        showVelocityOfNoteAtCursor();
    const bool isSilentYet = track && !heldKeys.trackOf(key.press);
    if (isSilentYet && keysAreArp)
        soundInArp(key, slidFrom, beginsChord);
    else if (isSilentYet)
        sound(key, *track);
    return key.press;
}

void Workspace::sound(const WaitingKeys::Key& key, int track)
{
    constexpr bool joins = true; // Another key can hold the same pitch there.
    if (const auto visit = visitOf(key.press)) {
        held.record(key.press, track, asPlayedOn(track, key.note), visit);
        silenced = {}; // The engine keeps only the last one of each track.
    } else {
        held.sound(key.press, track, asPlayedOn(track, key.note), Layer::main, std::nullopt, joins);
    }
    heldKeys.hold(key.press, key.note.pitch, track);
}

/// A key that writes sounds as the song will play it.
Note Workspace::asPlayedOn(int track, Note note) const
{
    if (isWritingKeys() || isRecordingKeys())
        note.instrument = instrumentOn(editor.song(), track, note);
    return note;
}

/// The first key decides it for all that come until none is held any more.
void Workspace::decideArp(const Note& ofFirstKey)
{
    arpTrack = cursorPosition.track;
    const auto* instrument = editor.song().findInstrument(asPlayedOn(arpTrack, ofFirstKey).instrument);
    const auto value = [&](Control control) {
        const auto& info = controlInfo(control);
        const auto set = instrument->controls.find(std::string{info.id});
        const auto stored = set == instrument->controls.end() ? std::nullopt : valueFrom(info, set->second);
        return stored.value_or(info.defaultValue);
    };
    keysAreArp = instrument && value(Control::arpeggio) != 0;
    if (!keysAreArp) {
        liveArp.reset();
        return;
    }

    // A new sound or an edit to its pitches takes precedence over the last chord played.
    const std::array settings{value(Control::arpeggio2), value(Control::arpeggio3),
                              value(Control::arpeggio4), value(Control::arpeggio5)};
    if (!liveArp || liveArp->sound != instrument->sound || liveArp->settings != settings)
        liveArp = LiveArp{instrument->sound, settings, std::nullopt};
}

Note Workspace::soundingArp(const ArpKeys& keys) const
{
    Note note = keys.sounding();
    if (!note.arp && liveArp)
        note.arp = liveArp->chord;
    return note;
}

void Workspace::soundInArp(const WaitingKeys::Key& key, Press slidFrom, bool beginsChord)
{
    if (beginsChord) {
        arpKeys = {};
        arpTrack = cursorPosition.track;
    }
    arpKeys.takeOut(slidFrom);
    arpKeys.add(key.press, asPlayedOn(arpTrack, key.note), key.isDown);
    held.soundTogether(arpKeys.presses(), arpTrack, soundingArp(arpKeys), beginsChord);
    heldKeys.hold(key.press, key.note.pitch, arpTrack);
    tellHeldArp();
}

/// At once, and without the keys that are held. So a melody is heard as it was played, whatever this turns out to be.
void Workspace::soundWaitingInArp(const WaitingKeys::Key& key)
{
    const bool isFirst = waitingArpKeys.isEmpty();
    waitingArpKeys.add(key.press, asPlayedOn(arpTrack, key.note), key.isDown);
    const auto* inRecording = recorded.find(key.press);
    const bool startsAgain = isFirst || (inRecording && inRecording->beginsNote);
    held.soundTogether(waitingArpKeys.presses(), arpTrack, soundingArp(waitingArpKeys), startsAgain, visitOf(key.press));
    heldKeys.hold(key.press, key.note.pitch, arpTrack);
}

/// It is known now where these keys belong. The note that sounds goes on with the chord that this makes.
void Workspace::settleArp(const WaitingKeys::Answer& answer)
{
    if (!keysAreArp || (answer.sameChord.empty() && answer.next.empty()))
        return;
    const Note heardNow = waitingArpKeys.firstNote();
    const auto visit = visitOf((answer.next.empty() ? answer.sameChord : answer.next).back().press);
    joinArp(answer.sameChord);
    if (!answer.next.empty()) {
        arpKeys = {};
        joinArp(answer.next);
    }
    arpKeys.goOnFrom(heardNow);
    tellHeldArp(); // A new melody note needs the chord that just ended.
    const ArpKeys& now = waitingArpKeys.isEmpty() ? arpKeys : waitingArpKeys;
    if (now.isHeld())
        held.soundTogether(now.presses(), arpTrack, soundingArp(now), false, visit);
    if (visit)
        goOnWiping();
}

void Workspace::joinArp(const WaitingKeys::Keys& keys)
{
    for (const auto& key : keys) {
        waitingArpKeys.takeOut(key.press);
        const bool isRefused = key.isDown && !heldKeys.trackOf(key.press);
        if (recorded.find(key.press))
            recordInArp(key);
        else if (!isRefused)
            arpKeys.add(key.press, asPlayedOn(arpTrack, key.note), key.isDown);
    }
}

/// Writes the arp note on the step of this key, with all keys of the chord so far.
void Workspace::recordInArp(const WaitingKeys::Key& key)
{
    const auto own = *recorded.find(key.press);
    const Note note = asPlayedOn(arpTrack, key.note);
    arpKeys.add(key.press, note, key.isDown);
    if (own.beginsNote)
        arpKeys.goOnFrom(note);
    tellTakeOfSteps();
    take->wipeOn({arpTrack});
    auto chordNote = noteOfKeys(arpKeys.firstNote(), arpKeys.pitches());
    chordNote.offset = own.offset;
    if (take->press(arpTrack, chordNote, own.visit))
        recorded.placeTogether(key.press, arpTrack);
    else
        recorded.forget(key.press);
}

/// The step for which a key of a recording counts.
std::optional<std::uint32_t> Workspace::visitOf(Press press) const
{
    const auto* key = recorded.find(press);
    return key ? std::optional(key->visit) : std::nullopt;
}

std::optional<Note> Workspace::heldArpNote() const
{
    const auto pitches = arpKeys.pitches();
    if (!arpKeys.isHeld() || pitches.size() < 2)
        return std::nullopt;
    return noteOfKeys(arpKeys.firstNote(), pitches);
}

void Workspace::tellHeldArp()
{
    const auto now = heldArpNote();
    if (!now && toldArpNote && liveArp)
        liveArp->chord = toldArpNote->arp;
    if (std::exchange(toldArpNote, now) != now)
        tellModeChanged();
}

std::optional<int> Workspace::trackWhileWaiting(Pitch pitch) const
{
    if (keysAreArp)
        return arpTrack;
    if (!chord)
        return heldKeys.trackFor(pitch, cursorPosition.track, Press::none);
    const auto same = heldKeys.trackOf(waitingKeys.keyWith(pitch));
    return same ? same : chord->trackFor(pitch, heldKeys);
}

/// Whether there are more notes than tracks with this one, and somebody has let go of one of them already. Then the
/// new key cannot be meant for the chord.
bool Workspace::needsMoreFingersThanAreDown(Pitch added) const
{
    if (!chord || chord->isArpNote() || (chord->isWholeHeld() && waitingKeys.isWholeHeld()))
        return false;
    auto others = waitingKeys.pitches();
    std::erase_if(others, [this](Pitch pitch) { return chord->hasNote(pitch); });
    const bool isNew = !chord->hasNote(added) && std::ranges::find(others, added) == others.end();
    return isNew && chord->size() + static_cast<int>(others.size()) >= ChordTracks::count;
}

/// Writes keys and gives them a track, now that it is known where they belong.
void Workspace::settle(const WaitingKeys::Answer& answer)
{
    auto sameChord = answer.sameChord;
    refuseSilent(sameChord);
    joinAll(sameChord);
    if (answer.next.empty())
        return settleArp(answer);
    beginNextChord(answer.next);
    joinAll(answer.next);
    giveFreeTracks(); // Those that still wait can have been too many for the older chord.
    settleArp(answer);
}

/// The same for those that have waited long enough by then.
void Workspace::settleUntil(WaitingKeys::Time now)
{
    placeRecorded(now);
    if (!recorded.find(waitingKeys.oldest()))
        settle({.sameChord = waitingKeys.takeSettled(now)});
}

/// For keys that wait and could not sound yet.
void Workspace::giveFreeTracks()
{
    waitingKeys.giveTracks([this](const WaitingKeys::Key& key) {
        const auto track = trackWhileWaiting(key.note.pitch);
        if (track && key.isDown)
            sound(key, *track);
        return track.has_value();
    });
}

void Workspace::refuseSilent(WaitingKeys::Keys& keys)
{
    for (const auto& key : keys)
        if (!key.hasTrack)
            refuse(key);
    std::erase_if(keys, [](const auto& key) { return !key.hasTrack; });
}

void Workspace::joinAll(const WaitingKeys::Keys& keys)
{
    for (const auto& key : keys)
        join(key);
}

void Workspace::join(const WaitingKeys::Key& key)
{
    if (isWritingKeys()) {
        if (pressToWrite(key, Press::none) == Press::none)
            refuse(key);
        return;
    }
    if (!pressToHear(key, Press::none))
        refuse(key);
}

void Workspace::refuse(const WaitingKeys::Key& key)
{
    held.letGo(key.press);
    heldKeys.letGo(key.press);
    recorded.forget(key.press);
    listeners.call([&key](Listener& listener) { listener.keyStaysSilent(key.press); });
}

void Workspace::holdTogether()
{
    settleUntil(WaitingKeys::Time::max());
}

void Workspace::settleWaitingKeys()
{
    // A key can have gone up a little before we hear of it. After a moment in which the screen was busy, that can even
    // come after this look. So only the time of the look before counts.
    constexpr std::chrono::milliseconds longestWayOfKey{20};
    settleUntil(std::exchange(lastLook, keyClock()) - longestWayOfKey);
    if (waitingKeys.isEmpty())
        settleSoon.stopTimer();
}

void Workspace::endChord()
{
    chord.reset();
    if (openStep == StepOf::chord)
        collectStepOf(StepOf::nobody);
}

/// No other key can join the chord, and what comes next is another undo step.
void Workspace::closeChord()
{
    if (!chord)
        return;
    holdTogether();
    endChord();
}

/// The same, and what was played is selected, as after any note.
void Workspace::finishChord()
{
    if (!chord)
        return;
    holdTogether();
    // Locked pads can be in unrelated pattern rows. Keep the cursor on its chosen track.
    const auto played = chord->isPads() && editor.song().trackLock ? SlotRect::single(cursorPosition) : chord->box();
    endChord();
    selectWritten(played);
}

/// The chord is over, although some of its keys can be down for another moment. What waits still waits.
void Workspace::beginNextChord(const WaitingKeys::Keys& firstKeys)
{
    const auto stays = [&](Press press) {
        return waitingKeys.contains(press) ||
               std::ranges::find(firstKeys, press, &WaitingKeys::Key::press) != firstKeys.end();
    };
    heldKeys.othersLeave(stays);
    if (!chord)
        return;
    const SlotRect played = chord->box();
    endChord();
    selectWritten(played);
}

void Workspace::letGo(Press press, std::optional<LiveEngine::Clock::time_point> when)
{
    const auto at = when ? *when : keyClock();
    if (recorded.find(press))
        return letGoInRecording(press, at);
    held.letGo(press);
    arpKeys.letGo(press);
    waitingArpKeys.letGo(press);
    const bool wasHeld = heldKeys.letGo(press);
    const bool belongsToChord = isWritingKeys() ? chord && chord->contains(press) : wasHeld;
    if (recorded.find(waitingKeys.oldest())) {
        giveFreeTracks(); // It is from before the recording, and they do not wait for it.
    } else if (belongsToChord || waitingKeys.contains(press)) {
        settle(waitingKeys.letGo(press, at));
        if (chord && chord->letGo(press))
            finishChord();
    }
    tellHeldArp();
}

void Workspace::setDragAction(DragAction action)
{
    followedInHistory.reset();
    if (std::exchange(chosenDragAction, action) != action)
        tellModeChanged();
}

void Workspace::setDragging(bool isDragging, HeldSlider graph)
{
    draggedGraph = graph;
    holdTogether();
    const bool hasEnded = std::exchange(gridIsHeld, isDragging) && !isDragging;
    if (gridIsHeld) {
        closeChord(); // Or the cursor could move on in the middle of the drag.
    } else {
        letGoOfNotes();
        forgetTriedChange();
    }
    followPlayback();
    if (hasEnded)
        tellModeChanged(); // What was not possible during the drag, such as Clone to the right, is possible again.
}

bool Workspace::canClone() const
{
    return !cursorFollows() && holdsNoteOrStop(copyFrom(editSlots()));
}

void Workspace::pressClone()
{
    if (gridIsHeld) {
        if (isHalfDone())
            cancelHalfDone();
        return;
    }
    holdTogether();
    if (isCloning() || !canClone())
        cancelHalfDone();
    else
        beginHalfDone(CopyOnPointer{});
}

void Workspace::pressSelect()
{
    if (gridIsHeld) {
        if (isHalfDone())
            cancelHalfDone();
        return;
    }
    holdTogether();
    if (const auto* corners = openSelection()) {
        select(corners->box());
        cancelHalfDone(); // It is still there when exactly this was selected already.
    } else {
        beginHalfDone(OpenSelection{.from = cursorPosition, .to = cursorPosition});
    }
}

void Workspace::setSecondCorner(SlotPosition slot)
{
    if (!isSelecting())
        return;
    auto& corners = std::get<OpenSelection>(halfDone->what);
    if (std::exchange(corners.isSecondCornerSet, true) && corners.to == slot)
        return;
    corners.to = slot;
    tellModeChanged();
}

void Workspace::beginPatternSelection()
{
    holdTogether();
    const OrderSlot anchor{shownPlace(), selectedRow().value_or(0)};
    beginHalfDone(OpenPatternSelection{anchor, anchor});
}

void Workspace::moveSecondCorner(SlotDistance wanted)
{
    if (const auto* box = openPatternSelection()) {
        const int last = static_cast<int>(editor.song().order.size()) - 1;
        const OrderSlot next{std::clamp(box->to.place + wanted.steps, 0, last),
                             std::clamp(box->to.row + wanted.tracks, 0, rowCount - 1)};
        if (next != box->to) {
            std::get<OpenPatternSelection>(halfDone->what).to = next;
            tellModeChanged();
        }
        return;
    }
    if (!isSelecting())
        return;
    const SlotPosition before = openSelection()->to;
    const SlotDistance distance = limitToGrid(SlotRect::single(before), wanted);
    setSecondCorner({before.track + distance.tracks, before.step + distance.steps});
}

void Workspace::beginHalfDone(HalfDone what)
{
    closeChord(); // Or the cursor could move on in the middle of it.
    halfDone = HalfDoneHere{.what = what, .patterns = shownPatterns()};
    tellModeChanged();
}

void Workspace::cancelHalfDone()
{
    if (forgetHalfDone())
        tellModeChanged();
    followPlayback(); // The screen may have waited for this.
}

/// Returns whether there was something. Then the listeners still have to hear of it.
bool Workspace::forgetHalfDone()
{
    if (!halfDone)
        return false;
    holdTogether(); // While the gesture still holds, so keys that came during it are only heard.
    halfDone.reset();
    return true;
}

void Workspace::dropSelection(SlotDistance wanted, DragAction action)
{
    holdTogether();
    const auto source = editSlots();
    const SlotDistance distance = limitToGrid(source, wanted);
    if (distance == SlotDistance{})
        return;
    const WholeAction whole{*this};
    const auto command = action == DragAction::move ? commands().move : commands().copy;
    const auto landed = cells.translated(distance.steps, distance.tracks);
    if (change(command(shownPlace(), source, distance)))
        selectCells(landed);
}

void Workspace::carrySelection(SlotDistance further)
{
    if (isDragging() || gridIsCovered || (!isCarriedHere() && !pickUpSelection()))
        return;
    const auto& [tracks, steps] = carried->distance;
    const auto next = limitToGrid(carried->source, {tracks + further.tracks, steps + further.steps});
    if (next != carried->distance)
        carryTo(next);
}

bool Workspace::pickUpSelection()
{
    dropCarried();
    holdTogether();
    finishChord();
    if (!isAnythingSelected())
        return false;
    hold(nullptr);
    collectStepOf(StepOf::carry);
    carried = Carried{.start = editor.snapshot(), .before = selectedNow(), .source = editSlots(),
                      .place = shownPlace(), .now = editor.snapshot()};
    return true;
}

bool Workspace::isCarriedHere() const
{
    const bool isOpen = openStep == StepOf::carry || take; // A take collects it in its own step.
    return carried && isOpen && carried->now == editor.snapshot() && carried->place == shownPlace() &&
           cells == carried->before.cells.translated(carried->distance.steps, carried->distance.tracks);
}

/// Always from where it began, or it would erase what it passes over.
bool Workspace::carryTo(SlotDistance distance)
{
    auto command = commands().move(carried->place, carried->source, distance);
    command.change = [start = carried->start, move = std::move(command.change)](Song& song) {
        song = *start;
        return move(song);
    };
    const WholeAction whole{*this};
    if (!edit(command))
        return false;
    carried->distance = distance;
    carried->now = editor.snapshot();
    const auto& [cursor, selection] = carried->before;
    placeSelection({cursor.track + distance.tracks, cursor.step + distance.steps},
                   selection.translated(distance.steps, distance.tracks));
    return true;
}

void Workspace::dropCarried()
{
    if (!carried)
        return;
    holdTogether(); // Keys that still wait were pressed during the move, so they are only heard.
    const bool hasMoved = carriedFrom().has_value();
    if (openStep == StepOf::carry)
        collectStepOf(StepOf::nobody);
    if (hasMoved)
        rememberSelection({carried->start, carried->before});
    carried.reset();
    followPlayback();
    tellModeChanged();
}

void Workspace::putCarriedBack()
{
    if (isCarriedHere())
        carryTo({});
    dropCarried();
}

std::optional<SlotRect> Workspace::carriedFrom() const
{
    if (!isCarriedHere() || carried->distance == SlotDistance{})
        return std::nullopt;
    return carried->source;
}

void Workspace::setWriting(bool shouldWrite)
{
    followedInHistory.reset();
    if (writing == shouldWrite)
        return;
    holdTogether();
    finishChord();
    writing = shouldWrite;
    if (showsBack()) {
        if (!writing)
            hasEnteredColumn = false;
        armingChanged();
        followNote();
    }
    beginOrEndTake();
    tellModeChanged();
}

void Workspace::setGridCovered(bool isCovered)
{
    if (gridIsCovered == isCovered)
        return;
    dropCarried();
    holdTogether();
    finishChord();
    gridIsCovered = isCovered;
    tellModeChanged();
}

void Workspace::setRecordOn(bool shouldRecord)
{
    followedInHistory.reset();
    if (std::exchange(recordOn, shouldRecord) == shouldRecord)
        return;
    sweepStarts.clear();
    if (isArmed()) {
        followNote();
        controlsChanged();
    }
    beginOrEndTake();
    if (playing && recordOn)
        followPlayback();
    tellModeChanged();
}

/// Call it after anything that isRecording() depends on. Whoever ends the recording lets go of the key with it. While
/// something of that still waits for its step, the take goes on.
void Workspace::beginOrEndTake()
{
    tellWhyNothingIsRecorded();
    if (isRecording() == take.has_value())
        return;
    if (!take)
        return beginTake();
    letGoOfAllRecorded(keyClock());
    take->setWiping(false);
    // What is done on the back is no part of the take, nor of its Undo step.
    if (!playing || showsBack() || reverseNow == Reverse::sound)
        take->finishInSilence();
    if (!take->isWaiting())
        endTake();
}

void Workspace::tellWhyNothingIsRecorded()
{
    const bool isHeldBack = wantsToRecord() && reverseNow == Reverse::sound;
    if (!std::exchange(isRecordingHeldBack, isHeldBack) && isHeldBack)
        say("Record writes nothing while Reverse is red.");
}

void Workspace::finishRecording()
{
    if (!take)
        return;
    setRecordOn(false);
    if (!take)
        return;
    take->finishInSilence();
    endTake();
}

void Workspace::beginTake()
{
    holdTogether();
    finishChord();
    collectStepOf(StepOf::take);
    const auto write = [this](const Command& command) {
        const WholeAction typing{*this, WholeAction::Kind::typing};
        return edit(command);
    };
    take.emplace(editor, write, [this] { return playOptions(); });
    take->turn(direction());
    hearSteps();
    constexpr int millisecondsBetweenLooks = 10; // Until the step comes round again, what waits must be in the song.
    hearStepsSoon.startTimer(millisecondsBetweenLooks);
}

/// Also when it still waits to hear where the song goes.
void Workspace::endTakeAtOnce()
{
    beginOrEndTake();
    if (!take)
        return;
    take->finishInSilence();
    endTake();
}

void Workspace::endTake()
{
    hearStepsSoon.stopTimer();
    recorded.clear();
    silenced = {};
    take.reset();
    collectStepOf(StepOf::nobody);
}

void Workspace::hearSteps()
{
    if (!take)
        return;
    if (!recorded.isEmpty())
        settleWaitingKeys();
    tellTakeOfSteps();
    silenceWhatIsWiped();
    if (!isRecording() && !take->isWaiting())
        endTake();
}

void Workspace::tellTakeOfSteps()
{
    heardSteps.update(engine, editor.song().order, playCommand);
    const bool wipes = isRecording() && toggles.isOn(Toggle::recordingWipes);
    take->setWiping(wipes);
    // As long as a key waits, nobody knows on which tracks old notes go from its step on.
    const auto waiting = wipes ? recorded.waiting() : std::vector<RecordedKeys::Key>{};
    for (const auto& step : heardSteps.steps())
        if (waiting.empty() || step.visit.number < waiting.front().visit)
            take->reach(step.visit);
}

/// The sound is made ahead, so what is about to be wiped has to be left out before its step begins. A key that waits
/// sounds already, and an old note on its track would cut it off.
void Workspace::silenceWhatIsWiped()
{
    if (heardSteps.steps().empty())
        return;
    std::vector<int> tracksOfWaiting;
    for (const auto& key : recorded.waiting())
        if (const auto track = heldKeys.trackOf(key.press))
            tracksOfWaiting.push_back(*track);
    const auto next = take->silenceAfter(heardSteps.steps().back().visit, tracksOfWaiting);
    if (std::exchange(silenced, next) == next)
        return;
    for (const int track : next.tracks)
        engine.leaveOut(track, next.visit);
}

/// After a key: the take hears of the steps that had to wait for it. The engine keeps only the last step to leave out on
/// each track, also from a key, so it is told again of the next one.
void Workspace::goOnWiping()
{
    tellTakeOfSteps();
    silenced = {};
    silenceWhatIsWiped();
}

RecordedStart Workspace::startAt(LiveEngine::Clock::time_point when, bool together) const
{
    if (together)
        return recorded.newestStart();
    return heardSteps.nearestTo(when, heard.delaySeconds(), snap, editor.song(), direction());
}

std::uint32_t Workspace::visitAt(LiveEngine::Clock::time_point when) const
{
    return heardSteps.nearestTo(when, heard.delaySeconds(), RecSnap::one, editor.song(), direction()).visit;
}

void Workspace::letGoInRecording(Press press, LiveEngine::Clock::time_point when)
{
    heldKeys.letGo(press);
    waitingArpKeys.letGo(press);
    waitingKeys.lift(press);
    placeRecorded(when);
    giveFreeTracks();
    if (recorded.find(press)) {
        tellTakeOfSteps();
        recorded.letGo(press, visitAt(when));
        arpKeys.letGo(press);
        placeRecorded(when);
    }
    // Without a stop until now, it ends where it would get one.
    const auto* key = recorded.find(press);
    held.letGo(press, key ? std::optional(std::max(*key->up, key->visit + 1)) : std::nullopt);
    tellHeldArp();
}

/// Writes the keys that need not wait any longer. Each one can take the track of a key that is up by then.
void Workspace::placeRecorded(WaitingKeys::Time now)
{
    writeStops();
    while (recorded.find(waitingKeys.oldest())) {
        const bool areOlderHeld = recorded.isAnyPlacedHeld();
        auto keys = waitingKeys.takeFirst(now, areOlderHeld);
        if (keys.empty())
            return;
        if (keysAreArp) {
            settleArp(areOlderHeld ? WaitingKeys::Answer{.sameChord = keys} : WaitingKeys::Answer{.next = keys});
        } else {
            refuseSilent(keys);
            writeRecorded(keys);
        }
        writeStops();
    }
}

void Workspace::writeStops()
{
    const auto ended = recorded.takeEnded();
    if (keysAreArp)
        return endArpNote(ended);
    for (const auto& key : ended)
        held.letGo(key.press, take->release(*key.track, *key.up));
}

/// All keys of an arp note have one stop, where the last of them goes up. While others are held, the note goes on.
void Workspace::endArpNote(const std::vector<RecordedKeys::Key>& ended)
{
    if (ended.empty())
        return;
    const bool goesOn = recorded.isAnyPlacedHeld();
    const auto last = std::ranges::max_element(ended, {}, [](const auto& key) { return *key.up; });
    const auto end = goesOn ? 0 : take->release(*last->track, *last->up);
    for (const auto& key : ended)
        held.letGo(key.press, goesOn ? std::max(*key.up, key.visit + 1) : end);
}

/// Ends their notes, also when the fingers stay down.
void Workspace::letGoOfAllRecorded(LiveEngine::Clock::time_point when)
{
    holdTogether();
    for (const Press press : recorded.allDown()) {
        tellTakeOfSteps();
        recorded.letGo(press, visitAt(when));
        heldKeys.letGo(press);
        arpKeys.letGo(press);
    }
    writeStops();
    recorded.clear();
    tellHeldArp();
}

/// Returns Press::none when the key is one too many.
Press Workspace::pressToRecord(const Note& note, Press slidFrom, LiveEngine::Clock::time_point when)
{
    const int cursorTrack = cursorPosition.track;
    if (!recorded.isEmpty() && recorded.firstTrack() != cursorTrack)
        letGoOfAllRecorded(when);
    settleUntil(when);
    tellTakeOfSteps();
    const bool hasSlid = slidFrom != Press::none;
    const bool areOthersHeld = recorded.isAnyHeld();
    if (!areOthersHeld)
        decideArp(note); // Also while keys from before the recording are held.
    const bool isTogether = !hasSlid && areOthersHeld && waitingKeys.isTogetherWithLast(when);

    WaitingKeys::Key key{.press = held.newPress(), .note = note};
    recorded.add(key.press, note.pitch, startAt(when, isTogether), cursorTrack);
    if (keysAreArp) {
        pressToRecordInArp(key, slidFrom, !hasSlid && waitsInRecording(key, when, areOthersHeld), areOthersHeld);
        return key.press;
    }
    const auto track = heldKeys.trackFor(note.pitch, cursorTrack, slidFrom);
    key.hasTrack = track.has_value();
    if (track)
        sound(key, *track); // At once, whatever it turns out to be.
    if (!hasSlid && waitsInRecording(key, when, areOthersHeld)) {
        silenceWhatIsWiped();
        return key.press;
    }
    if (!track) {
        recorded.forget(key.press);
        return Press::none;
    }
    recorded.leave(slidFrom);
    writeRecorded({key});
    return key.press;
}

/// Every key waits here, also the first one, unless it comes right after the last one of a chord that is written.
bool Workspace::waitsInRecording(const WaitingKeys::Key& key, LiveEngine::Clock::time_point when, bool areOthersHeld)
{
    constexpr bool firstWaits = true;
    const bool waits = waitingKeys.press(key, when, areOthersHeld, firstWaits);
    if (waits)
        lastLook = keyClock();
    return waits;
}

/// A key that begins a note on a step of its own is heard as that note begins, and not only as a change of the chord.
void Workspace::pressToRecordInArp(const WaitingKeys::Key& key, Press slidFrom, bool waits, bool areOthersHeld)
{
    if (waits) {
        if (!areOthersHeld)
            waitingArpKeys = {};
        soundWaitingInArp(key);
        return goOnWiping();
    }
    recorded.leave(slidFrom);
    arpKeys.takeOut(slidFrom);
    if (!recorded.isAnyPlacedHeld())
        arpKeys = {};
    heldKeys.hold(key.press, key.note.pitch, arpTrack);
    recordInArp(key);
    held.soundTogether(arpKeys.presses(), arpTrack, soundingArp(arpKeys), true, visitOf(key.press));
    goOnWiping();
    tellHeldArp();
}

void Workspace::writeRecorded(const WaitingKeys::Keys& keys)
{
    tellTakeOfSteps();
    const auto placed = recorded.place(keys);
    take->wipeOn(recorded.tracksOfChord(placed));
    for (const auto& [key, track] : placed)
        if (track)
            writeRecorded(key, *track);
        else
            refuse(key);
    goOnWiping();
}

/// A key that the take does not write is still heard.
void Workspace::writeRecorded(const WaitingKeys::Key& key, int track)
{
    if (!recorded.find(key.press))
        return; // The same pitch came twice.
    const auto own = *recorded.find(key.press);
    auto note = key.note;
    note.offset = own.offset;
    if (!take->press(track, note, own.visit))
        return recorded.forget(key.press);
    if (key.isDown && !heldKeys.trackOf(key.press))
        if (const auto freeTrack = trackWhileWaiting(key.note.pitch))
            sound(key, *freeTrack);
    if (heldKeys.trackOf(key.press) != track)
        engine.leaveOut(track, own.visit); // It is heard already.
}

Note Workspace::nextNote(Pitch pitch) const
{
    return {.pitch = pitch, .instrument = currentInstrument, .velocity = nextVelocity, .glide = false};
}

/// Says why not when it has none.
bool Workspace::hasSoundFor(const Note& note)
{
    if (editor.song().findInstrument(note.instrument))
        return true;
    needsSound = note.instrument;
    say(chooseSoundFirst);
    return false;
}

/// The message goes as soon as somebody has done what it asks for.
void Workspace::lookForNeededSound()
{
    if (!needsSound || !editor.song().findInstrument(*needsSound))
        return;
    needsSound.reset();
    takeBack(chooseSoundFirst);
}

std::optional<Note> Workspace::noteInsteadOfStop(SlotPosition stop)
{
    Pitch pitch{60}; // Middle C.
    for (int step = stop.step - 1; step >= 0; --step) {
        if (const auto before = noteAt({stop.track, step})) {
            pitch = before->pitch;
            break;
        }
    }
    Note note = nextNote(pitch);
    note.instrument = instrumentOn(editor.song(), stop.track, note);
    return hasSoundFor(note) ? std::optional(note) : std::nullopt;
}

void Workspace::enterNote(Pitch pitch)
{
    if (showsBack())
        return;
    if (change(setSlot(shownPlace(), cursorPosition, nextNote(pitch))))
        selectWritten(SlotRect::single(cursorPosition));
}

void Workspace::enterStop()
{
    if (showsBack())
        return;
    holdTogether();
    finishChord();
    const SlotRect tracks = selectedSlots; // After a chord, those of the chord.
    std::vector<NewSlot> stops;
    for (int track = tracks.track; track < tracks.track + tracks.tracks; ++track)
        stops.push_back({{track, cursorPosition.step}, Stop{}});
    if (change(setSlots(shownPlace(), std::move(stops))) && toggles.isOn(Toggle::moveCursorAfterNote))
        moveCursorOn(tracks);
}

void Workspace::enterBreak()
{
    finishChord();
    change(setSlot(shownPlace(), cursorPosition, PatternBreak{}));
}

std::optional<Note> Workspace::noteAtCursor() const
{
    return noteAt(cursorPosition);
}

void Workspace::setVelocity(Velocity velocity, HeldSlider slider)
{
    nextVelocity = velocity;
    if (!showsBack() && !cursorFollows())
        changeDuringChord(iconsequence::setVelocity(shownPlace(), slotsOfNoteSliders(), velocity), slider);
    tellModeChanged();
}

std::optional<Note> Workspace::noteForOffset() const
{
    if (showsBack())
        return std::nullopt;
    if (const auto note = noteAtCursor(); note || !toggles.isOn(Toggle::velocityChangesSelection))
        return note;
    return firstSelectedNote();
}

std::optional<Note> Workspace::firstSelectedNote() const
{
    const auto area = editSlots();
    for (int track = area.track; track < area.track + area.tracks; ++track)
        for (int step = area.step; step < area.step + area.steps; ++step)
            if (area.contains({track, step}))
                if (auto note = noteAt({track, step}))
                    return note;
    return std::nullopt;
}

void Workspace::setOffset(NoteOffset offset, HeldSlider slider)
{
    if (!cursorFollows() && noteForOffset())
        change(iconsequence::setOffset(shownPlace(), slotsOfNoteSliders(), offset), slider);
}

SlotRect Workspace::slotsOfNoteSliders() const
{
    return toggles.isOn(Toggle::velocityChangesSelection) ? editSlots() : SlotRect::single(cursorPosition);
}

std::optional<Note> Workspace::chosenArpNote() const
{
    const auto note = showsBack() || cursorFollows() ? std::nullopt : noteAtCursor();
    return note && note->arp ? note : std::nullopt;
}

void Workspace::setArpPitch(std::size_t which, std::optional<int> semitones, HeldSlider slider)
{
    if (!chosenArpNote())
        return;
    const auto rect = slotsOfNoteSliders();
    // The undo group can also contain a recording or a sound control released before Escape.
    if (slider && isHeld(slider) && arpBeforeDrag.empty()) {
        for (int track = rect.track; track < rect.track + rect.tracks; ++track)
            for (int step = rect.step; step < rect.step + rect.steps; ++step) {
                const SlotPosition at{track, step};
                const auto* note = std::get_if<Note>(&shownSlot(at));
                if (rect.contains(at) && note && note->arp)
                    arpBeforeDrag.push_back({at, *note});
            }
    }
    change(iconsequence::setArpPitch(shownPlace(), rect, which, semitones), slider);
}

std::optional<bool> Workspace::glideAtCursor() const
{
    if (showsBack()) {
        const auto back = shownAutomation();
        if (const auto atCursor = back.find(cursorPosition); atCursor != back.end())
            return atCursor->second.glide;
        for (const auto& [slot, note] : back)
            if (cells.contains(slot.step, slot.track))
                return note.glide;
    } else {
        if (const auto note = noteAtCursor())
            return note->glide;
        if (const auto note = firstSelectedNote())
            return note->glide;
    }
    return std::nullopt;
}

void Workspace::setGlideAtCursor(bool shouldGlide)
{
    change(commands().setGlide(shownPlace(), editSlots(), shouldGlide));
}

InstrumentNumber Workspace::instrumentForEditing() const
{
    return padTarget ? editor.song().padInstrument(*padTarget).value_or(instrument()) : instrument();
}

void Workspace::targetPadSound(std::optional<PadNumber> pad)
{
    if (std::exchange(padTarget, pad) != pad)
        tellModeChanged();
}

void Workspace::setInstrument(InstrumentNumber instrument)
{
    targetPadSound(std::nullopt);
    followedInHistory.reset();
    instrumentOfFront.reset();
    if (instrument == currentInstrument)
        return;
    if (editor.song().trackLock && !isArmed() && !openedNote)
        return goToTrackOf(instrument);
    playNextKeyWith(instrument);
    tellModeChanged();
}

/// What asks for a sound goes on asking only for this one.
void Workspace::playNextKeyWith(InstrumentNumber instrument)
{
    currentInstrument = instrument;
    if (needsSound)
        needsSound = instrument;
    lookForNeededSound();
    releasePreset(chosenPresetPress);
}

/// The cursor stays on its step.
void Workspace::goToTrackOf(InstrumentNumber instrument)
{
    const SlotPosition there{instrument.value() - 1, cursorPosition.step};
    if (isDragging() || !isInGrid(there))
        return;
    placeCursor(there, SlotRect::single(there));
}

/// In Instrument Track Lock Mode, the current instrument is that of the cursor's track. Returns whether it is another
/// one now. Then the listeners still have to hear of it.
bool Workspace::followTrackOfCursor()
{
    if (!editor.song().trackLock || isArmed() || openedNote)
        return false;
    const auto instrument = instrumentOfTrack(cursorPosition.track);
    if (currentInstrument == instrument)
        return false;
    playNextKeyWith(instrument);
    return true;
}

void Workspace::hearChosenWaveform(const Note& note)
{
    if (playing)
        return;
    const Instrument* shown = noteOnControls() && !isArmed() ? songOnControls().findInstrument(note.instrument) : nullptr;
    const auto count = static_cast<int>(editor.song().instruments.size());
    if (!shown || count >= InstrumentNumber::highest)
        return hearChosenPreset(note);
    soundInNote = *shown;
    sendSong();
    Note inNote = note;
    inNote.instrument = InstrumentNumber{count + 1};
    hearChosenPreset(inNote);
}

void Workspace::hearChosenPreset(const Note& note, bool isChosenAgain)
{
    releasePreset(chosenPresetPress);
    chosenPresetPress = shortPresetPress;
    const bool isLeftToSong = !isChosenAgain && isHeardInSong(note.instrument);
    if (!isLeftToSong && !held.isHeld(cursorPosition.track))
        held.sound(chosenPresetPress, cursorPosition.track, note, layerBesideSong(), chosenSoundLength);
}

Press Workspace::holdPreset(Note note, PresetSource source, bool isChosenAgain)
{
    releasePreset(chosenPresetPress);
    if ((!isChosenAgain && isHeardInSong(note.instrument)) || held.isHeld(cursorPosition.track))
        return Press::none;

    if (const auto* number = std::get_if<InstrumentNumber>(&source)) {
        note.instrument = *number;
    } else {
        // The engine takes only the newest song. Use the same slot as the eventual click so a
        // press and release between two audio blocks still play the right sound.
        auto song = std::make_shared<Song>(editor.song());
        const auto index = static_cast<std::size_t>(note.instrument.value() - 1);
        if (index == song->instruments.size())
            song->instruments.emplace_back();
        auto& slot = song->instruments.at(index);
        slot = std::get<std::reference_wrapper<const Instrument>>(source).get();
        slot.sound = Identity{};
        engine.setSong(std::move(song));
    }
    chosenPresetPress = held.newPress();
    held.sound(chosenPresetPress, cursorPosition.track, note, layerBesideSong());
    return chosenPresetPress;
}

void Workspace::releasePreset(Press press)
{
    if (press == Press::none || press != chosenPresetPress)
        return;
    held.letGo(std::exchange(chosenPresetPress, Press::none));
    if (press != shortPresetPress)
        sendSong();
}

bool Workspace::isAnythingSelected() const
{
    return !isEmpty(copyFrom(editSlots()));
}

int Workspace::selectedNotes() const
{
    if (showsBack())
        return 0;
    return static_cast<int>(
        std::ranges::count_if(copySlots(shownSlots(), editSlots()).slots,
                              [](const Slot& slot) { return std::holds_alternative<Note>(slot); }));
}

void Workspace::clear()
{
    holdTogether();
    const auto before = editor.snapshot();
    if (change(commands().clear(shownPlace(), editSlots())) && editor.snapshot() != before)
        tellErased();
}

void Workspace::tellErased()
{
    lastErasure = {keyClock(), editor.snapshot(), shownPatterns(), selectedNow()};
    listeners.call([](Listener& listener) { listener.erased(); });
}

float Workspace::redness() const
{
    using Milliseconds = std::chrono::duration<float, std::milli>;
    constexpr Milliseconds wholeRed{200}, untilGreen{1000};
    if (!lastErasure || lastErasure->song != editor.snapshot() || lastErasure->patterns != shownPatterns() ||
        lastErasure->selected != selectedNow())
        return 0;
    const Milliseconds since = keyClock() - lastErasure->when;
    return std::clamp((untilGreen - since) / (untilGreen - wholeRed), 0.0f, 1.0f);
}

void Workspace::cut()
{
    copy();
    change(commands().cut(shownPlace(), editSlots()));
}

void Workspace::copy()
{
    followedInHistory.reset();
    holdTogether();
    const auto area = editSlots();
    clipboards.at(static_cast<std::size_t>(sideInView)) =
        Copied{copyFrom(area), SlotPosition{area.track, area.step}};
    tellModeChanged();
}

void Workspace::copyPatternNotes(int row)
{
    const SlotRect pattern{row * tracksInPattern, 0, tracksInPattern, stepCount};
    clipboards.at(static_cast<std::size_t>(PatternSide::notes)) =
        Copied{copyOf(PatternSide::notes, editor.song(), shownColumn(), pattern), std::nullopt, true};
    tellModeChanged();
}

void Workspace::togglePasteWrap()
{
    wrapPaste = !wrapPaste;
    tellModeChanged();
}

void Workspace::paste()
{
    auto& clip = clipboards.at(static_cast<std::size_t>(sideInView));
    if (!clip)
        return;
    const WholeAction whole{*this};
    const SlotPosition topLeft = clip->wasOtherSongInView ? clip->from.value_or(cursorPosition) : cursorPosition;
    auto block = clip->block;
    if (clip->wholePattern) {
        auto& notes = std::get<SlotBlock>(block);
        notes.tracks -= inPattern(topLeft).track;
        notes.slots.resize(static_cast<std::size_t>(notes.tracks * notes.steps));
    }
    const bool replace = clip->wholePattern && inPattern(topLeft) == SlotPosition{};
    const PasteOptions options{.gaps = replace ? Gaps::erase : pasteGaps(),
                               .wrapSteps = sideInView == PatternSide::notes && wrapPaste};
    if (!change(pasteBlock(shownPlace(), topLeft, block, options)))
        return;
    clip->from.reset();
    const SlotPosition next = stepCursor(topLeft, stepsOf(clip->block));
    carryCursorTo(next, SlotRect::single(next)); // What was copied on the other side still goes where it was taken.
    if (const auto silent = silentAfterPaste(editor.song(), shownColumn(), topLeft, block, options);
        silent.isNotEmpty())
        say(silent);
}

void Workspace::copySelectionTo(SlotPosition topLeft)
{
    holdTogether();
    const SideBlock block = copyFrom(editSlots());
    if (!holdsNoteOrStop(block))
        return; // Gaps alone would only erase what lies beside this slot.
    const WholeAction whole{*this};
    if (const auto landing = landingOfCopyAt(topLeft))
        placeCopy(*landing);
    else
        pasteAt(topLeft, block);
}

void Workspace::copyNotesAt(SlotPosition slot)
{
    holdTogether();
    const WholeAction whole{*this};
    const auto grid = shownSlots();
    const auto filled = [&](SlotRect rect) {
        return std::ranges::any_of(copySlots(grid, rect).slots,
                                   [](const Slot& value) { return !std::holds_alternative<Empty>(value); });
    };
    const auto& from = selectedSlots;
    if (!filled(from)) {
        if (!std::holds_alternative<Empty>(grid.at(slot)))
            placeCopy({SlotRect::single(slot), CellSelection{{from.step, from.track, 1, 1}}});
        return;
    }

    if (std::abs(slot.track - from.track) < from.tracks && std::abs(slot.step - from.step) < from.steps)
        return;
    const auto to = SlotRect::spanning(slot, {slot.track + from.tracks - 1, slot.step + from.steps - 1});
    const SlotRect fits{from.track, from.step, to.tracks, to.steps};
    if (filled(fits))
        placeCopy({fits, rectangle(to)});
}

void Workspace::placeCopy(const Landing& landing)
{
    const MovedSelection::Side before{editor.snapshot(), selectedNow()};
    const auto box = landing.to.bounds();
    const SlotPosition topLeft{box.getY(), box.getX()};
    const bool isSingle = !cells.hasGaps() && selectedSlots.tracks * selectedSlots.steps == 1;
    if (!pasteAt(topLeft, copyFrom(landing.from)))
        return;
    selectCells(landing.to);
    rememberSelection(before);
    if (isSingle)
        soundSlotForABeat(topLeft);
}

/// Where a copy of the selection lands with its top left here, which can also be above the grid or to the left of it.
/// Empty when no note or stop of it fits.
std::optional<Workspace::Landing> Workspace::landingOfCopyAt(SlotPosition topLeft) const
{
    const auto bounds = cells.bounds();
    const int steps = topLeft.step - bounds.getX();
    const int tracks = topLeft.track - bounds.getY();
    const auto source = cells.clippedTo({-steps, -tracks, stepCount, trackCount});
    if (!source)
        return std::nullopt;
    const auto from = slotsIn(*source);
    if (!holdsNoteOrStop(copyFrom(from)))
        return std::nullopt;
    return Landing{from, source->translated(steps, tracks)};
}

/// The top left of a copy that touches the selection on this side.
SlotPosition Workspace::besideSelection(SlotDistance direction) const
{
    const auto box = cells.bounds();
    return {box.getY() + direction.tracks * box.getHeight(), box.getX() + direction.steps * box.getWidth()};
}

bool Workspace::canCloneToTheRight() const
{
    return !isDragging() && !cursorFollows() && landingOfCopyAt(besideSelection({.steps = 1}));
}

void Workspace::cloneToTheRight()
{
    if (canCloneToTheRight())
        copySelectionTo(besideSelection({.steps = 1}));
}

void Workspace::placeCloneBeside(SlotDistance direction)
{
    const SlotPosition topLeft = besideSelection(direction);
    if (!isCloning() || gridIsHeld || !landingOfCopyAt(topLeft))
        return;
    copySelectionTo(topLeft); // First, because the screen can go on to another column when Clone ends.
    cancelHalfDone();
}

void Workspace::eraseToTheLeft()
{
    holdTogether();
    finishChord();
    if (selectedSlots.step == 0)
        return;
    const SlotRect column{
        .track = selectedSlots.track, .step = selectedSlots.step - 1, .tracks = selectedSlots.tracks, .steps = 1};
    MovedSelection::Side before{editor.snapshot(), selectedNow()};
    const bool wasRed = redness() > 0;
    if (!change(commands().clear(shownPlace(), column)))
        return;
    const Selected next{{cursorPosition.track, column.step}, rectangle(column)};
    const bool hasErased = editor.snapshot() != before.song;
    if (wasRed && !hasErased)
        lastErasure->selected = next; // The rest of its time goes on there.
    placeSelection(next.cursor, next.cells);
    // Undo and Redo of what was erased before can have led here, or still lead here.
    for (auto& moved : movedSelections) {
        if (!moved.after.has(before.selected))
            continue;
        if (hasErased) {
            before.passed = moved.after.passed;
            before.passed.push_back(moved.after.selected);
        } else {
            moved.after.passed.push_back(selectedNow());
        }
    }
    if (hasErased) {
        rememberSelection(before);
        tellErased();
    }
}

/// After a change that has moved the selection from there to where it is now.
void Workspace::rememberSelection(const MovedSelection::Side& before)
{
    const auto step = editor.undoStepNumber();
    if (editor.snapshot() == before.song || !step)
        return;
    movedSelections.push_back({*step, before, {editor.snapshot(), selectedNow()}});
    std::erase_if(movedSelections, [this](const MovedSelection& moved) { return !editor.holdsStep(moved.step); });
}

/// When Undo or Redo has gone from one side of such a change to the other, selects what was selected there.
/// Only the step that was undone or redone is looked for. The songs are compared by what is in them, because a
/// wheel that is turned and turned back leaves an equal one.
void Workspace::crossMovedSelection(const Song& left, std::size_t step, bool isUndo)
{
    for (const auto& moved : movedSelections) {
        if (moved.step != step)
            continue;
        const auto& from = isUndo ? moved.after : moved.before;
        const auto& to = isUndo ? moved.before : moved.after;
        if (from.has(selectedNow()) && left == *from.song && editor.song() == *to.song) {
            placeSelection(to.selected.cursor, to.selected.cells);
            return;
        }
    }
}

/// The same for a pattern copied by right click.
void Workspace::selectSourceOrCopy(std::size_t step)
{
    const auto copied = std::ranges::find(placedPatterns, step, &PlacedPattern::step);
    const bool takesBack = stepNow == CopyStep::takeBack;
    if (copied == placedPatterns.end() || choice != (takesBack ? copied->choiceAfter : copied->choiceBefore))
        return;
    if (takesBack) {
        select(copied->source.place, copied->source.row, OrderSelection::placement, groupWasChosenLast, loopBeforeCopy);
        heldColumn.reset();
    } else {
        selectCopy(copied->copy);
    }
    choice = takesBack ? copied->choiceBefore : copied->choiceAfter;
}

/// After a step through the history.
CopyStep Workspace::copyStepOf(const std::optional<HistoryStep>& done) const
{
    if (!done)
        return CopyStep::none;
    const auto copied = std::ranges::find(placedPatterns, done->number, &PlacedPattern::step);
    if (copied == placedPatterns.end())
        return CopyStep::none;
    const bool isUndo = editor.undoStepNumber() != done->number;
    return isUndo == copied->isTakenOut ? CopyStep::place : CopyStep::takeBack;
}

Gaps Workspace::pasteGaps() const
{
    return toggles.isOn(Toggle::pastedGapsErase) ? Gaps::erase : Gaps::keep;
}

bool Workspace::pasteAt(SlotPosition topLeft, const SideBlock& block)
{
    return change(pasteBlock(shownPlace(), topLeft, block, {.gaps = pasteGaps()}));
}

void Workspace::transpose(int semitones)
{
    if (!showsBack())
        change(transposeSlots(shownPlace(), editSlots(), semitones));
}

void Workspace::rotate(int steps)
{
    change(commands().rotate(shownPlace(), selectedSlots, steps));
}

void Workspace::setInstrumentOfNotes()
{
    if (!showsBack())
        change(iconsequence::setInstrumentOfNotes(shownPlace(), editSlots(), currentInstrument));
}

void Workspace::undo()
{
    if (take) {
        holdTogether(); // What waits belongs to it too.
        const bool hasRecorded = editor.groupChangedSong();
        endTake();
        setRecordOn(false);
        if (!hasRecorded)
            return;
    }
    undoOrRedo(true);
}

void Workspace::redo()
{
    undoOrRedo(false);
}

void Workspace::undoOrRedo(bool isUndo)
{
    ++timesInHistory;
    dropCarried();
    releasePreset(chosenPresetPress);
    if (chord)
        holdTogether(); // What waits is written first, because it came last.
    const WholeAction whole{*this};
    const auto left = editor.snapshot();
    if (const auto step = goThroughHistory([&] { return isUndo ? editor.undo() : editor.redo(); })) {
        if (const auto side = changedSide(*left, editor.song()))
            turnOver(*side);
        crossMovedSelection(*left, step->number, isUndo);
        // While a chord goes on, the next key keeps the velocity that is set, unless this step changed the note itself.
        if (!chord)
            showVelocityOfNoteAtCursor();
    }
}

void Workspace::togglePlay()
{
    if (!playing)
        startPlaying();
    else if (stopPlaying())
        listeners.call([](Listener& listener) { listener.letGoOfKeys(); });
    else
        sayEngineIsBehind();
}

void Workspace::backToStart()
{
    closeChord();
    const PlayPosition start = playing ? whereToStartAgain() : startOfSong(editor.song());
    if (shownPlace() != start.place.value_or(0))
        choice = ++latestChoice;
    showPlace(start.place.value_or(0));
    // A jump and not a new start, so that nothing that sounds is cut off.
    if (!playing || jump(start.place, [&] { return engine.jumpTo(start); }))
        waitAt(start);
    followPlayback();
}

void Workspace::setLooping(bool shouldLoop)
{
    followedInHistory.reset();
    if (looping == shouldLoop)
        return;
    looping = shouldLoop;
    if (!sendPlayOptions()) {
        looping = !shouldLoop;
        return sayEngineIsBehind();
    }
    if (!shouldLoop)
        loopBeforeCopy.reset();
    tellModeChanged();
}

void Workspace::setMetronomeOn(bool shouldClick)
{
    if (metronomeOn == shouldClick)
        return;
    if (!engine.setMetronome(shouldClick))
        return sayEngineIsBehind();
    metronomeOn = shouldClick;
    tellModeChanged();
}

void Workspace::setHalfSpeed(bool shouldBeHalf)
{
    if (halfSpeed == shouldBeHalf)
        return;
    if (!engine.setHalfSpeed(shouldBeHalf))
        return sayEngineIsBehind();
    halfSpeed = shouldBeHalf;
    tellModeChanged();
}

void Workspace::setReverse(Reverse wanted)
{
    if (reverseNow == wanted)
        return;
    const bool isSent = wanted == Reverse::sound
                            ? engine.playSoundBackwards()
                            : engine.setDirection(wanted == Reverse::notes ? PlayDirection::backwards
                                                                           : PlayDirection::forwards);
    if (!isSent)
        return sayEngineIsBehind();
    reverseNow = wanted;
    beginOrEndTake();
    if (take) {
        tellTakeOfSteps();
        take->turn(direction());
        goOnWiping();
    }
    tellModeChanged();
}

void Workspace::prepareSoundBackwards(bool isLikely)
{
    if (reverseNow != Reverse::sound)
        engine.prepareSoundBackwards(isLikely);
}

std::optional<PlaceRange> Workspace::loopedPlaces() const
{
    if (!looping)
        return std::nullopt;
    if (const auto selected = group())
        return selected;
    const auto heldPlace = loopBeforeCopy ? findPlace(editor.song().order, *loopBeforeCopy) : std::nullopt;
    const int place = heldPlace.value_or(shownPlace());
    return PlaceRange{place, place};
}

PlayOptions Workspace::playOptions() const
{
    if (turnedTo)
        return {.loopPattern = true, .group = nextWhileWheelTurns()};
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
    const auto& order = editor.song().order;
    if (isHeard)
        return {placeOfTag(order, now.column), now.position.step};
    if (const auto place = waitingPlace ? findPlace(order, *waitingPlace) : std::nullopt)
        return {place, waitingPlayhead.step};
    // While stopped, what took the place of a deleted column takes over the playhead, too.
    const bool staysHere = !playing && identityAt(order, waitingPlayhead.place);
    return {staysHere ? waitingPlayhead.place : std::nullopt, waitingPlayhead.step};
}

bool Workspace::isPlayHeard() const
{
    return isUpToDate(heard.heard());
}

bool Workspace::isPlayingInBackground() const
{
    return goesOnInBackground() && !isHeard(heard.heard());
}

/// Whether it plays there, or waits for the song in view to end its step.
bool Workspace::goesOnInBackground() const
{
    const Playhead& now = heard.heardInBackground();
    return background.playing && (!background.isUpToDate(now) || now.state == PlayState::playing);
}

bool Workspace::isHeardInBackground() const
{
    return background.isHeard(heard.heardInBackground()) && !isHeard(heard.heard());
}

/// `background` notices it as if the song had ended by itself.
void Workspace::stopInBackground()
{
    if (goesOnInBackground() && !engine.stopInBackground())
        sayEngineIsBehind();
}

bool Workspace::isPlayheadShown() const
{
    return playhead().place == shownPlace();
}

/// Whether the place that plays is on screen, and not another one that somebody looks at meanwhile.
bool Workspace::watchesPlayback() const
{
    const auto onScreen = identityAt(knownOrder, shown);
    return playing && onScreen && onScreen->tag() == followed;
}

bool Workspace::change(const Command& command, HeldSlider slider)
{
    if (chord && touchesNotes(editor.song(), command))
        closeChord();
    return changeDuringChord(command, slider);
}

/// An open chord goes on, because it takes over what this changes.
bool Workspace::changeDuringChord(const Command& command, HeldSlider slider)
{
    hold(slider);
    if (!chord || wouldChange(editor.song(), command)) // Else it would only divide the undo step of the chord.
        collectStepOf(slider ? StepOf::slider : StepOf::nobody);
    return edit(command);
}

bool Workspace::edit(const Command& command)
{
    followedInHistory.reset(); // The person changed something.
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

void Workspace::hold(HeldSlider slider)
{
    if (heldSlider == slider)
        return;
    if (openStep == StepOf::slider)
        collectStepOf(StepOf::nobody);
    sweepStarts.clear();
    if (heldSlider)
        engine.endWrite();
    arpBeforeDrag.clear();
    heldSlider = slider;
}

void Workspace::letGoOfSlider(HeldSlider slider)
{
    if (heldSlider == slider)
        hold(nullptr);
}

void Workspace::undoWhatSliderDid(HeldSlider slider)
{
    if (isHeld(slider) && openStep == StepOf::slider)
        editor.takeBackGroup();
    letGoOfSlider(slider);
}

void Workspace::takeBackSlider(HeldSlider slider)
{
    if (isHeld(slider) && !arpBeforeDrag.empty()) {
        // Do not overwrite a note recorded in the meantime.
        std::erase_if(arpBeforeDrag, [&](const NewSlot& before) {
            const auto* now = std::get_if<Note>(&shownSlot(before.position));
            if (!now || !now->arp)
                return true;
            auto expected = std::get<Note>(before.slot);
            expected.arp = now->arp;
            return expected != *now;
        });
        // Restore the pitches before closing the group so only the other edits reach Undo.
        if (!arpBeforeDrag.empty())
            edit(setSlots(shownPlace(), std::move(arpBeforeDrag)));
        letGoOfSlider(slider);
        return;
    }
    undoWhatSliderDid(slider);
    followSong();
}

void Workspace::takeBackVelocity(Velocity beforeDrag, HeldSlider slider)
{
    undoWhatSliderDid(slider);
    nextVelocity = beforeDrag;
    followSong();
    showVelocityOfNoteAtCursor();
    tellModeChanged();
}

/// Where a chord and a slider alternate, each part is an undo step of its own. A take collects all of them.
void Workspace::collectStepOf(StepOf next)
{
    if (openStep == next || take)
        return;
    editor.endGroup();
    if (next != StepOf::nobody)
        editor.beginGroup();
    openStep = next;
}

/// What comes next belongs to no chord and to no slider that is held now.
void Workspace::endSteps()
{
    dropCarried();
    closeChord();
    hold(nullptr);
}

void Workspace::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &songChanges)
        followSong();
    else
        followPlayback();
}

/// After an edit of the order, the place that plays stays on screen, wherever it is now. So does an empty slot
/// tapped during playback or a copy placed by right click then. Otherwise the screen stays at its number.
void Workspace::followSong(std::optional<PlaceRange> groupNow)
{
    heardControls.followSong(editor.snapshot());
    const auto& order = editor.song().order;
    const int before = shown;
    const bool showsHeldColumn = heldColumn && heldColumn == identityAt(knownOrder, shown);
    if (watchesPlayback() || showsHeldColumn || loopBeforeCopy)
        shown = afterEdit(shown, knownOrder, order);
    shown = shownPlace();
    followSongInBackground();
    const bool showsAnother = shown != before;
    if (isArmed() && toldNote && !find(*toldNote))
        armingChanged();
    playTriedChange(); // Because the engine has just got the song without it.
    if (!areSamePlaces(knownOrder, order))
        rememberGroup();
    const bool isGroupElsewhere = std::exchange(selectedGroup, groupNow) != groupNow;
    groupWasChosenLast = groupWasChosenLast && selectedGroup;
    if (!areSamePlaces(knownOrder, order)) {
        if (const auto place = waitingPlace ? findPlace(order, *waitingPlace) : std::nullopt)
            waitingPlayhead.place = place;
        // The engine moves its group along with the edit, but not always as we do.
        if (engineOptions && engineOptions->group)
            engineOptions.reset();
        knownOrder = order;
        sendPlayOptions();
    }
    const bool endsHalfDone = halfDone && halfDone->patterns != shownPatterns() && forgetHalfDone();
    const bool isOtherNote = followNote(); // Or Instrument Track Lock Mode was switched on just now.
    if (showsAnother)
        listeners.call([](Listener& listener) { listener.shownPlaceChanged(); });
    if (isGroupElsewhere || endsHalfDone || isOtherNote)
        tellModeChanged();
    lookForNeededSound();
}

/// Where the group is in the order that is about to change. No more of them than there are steps to undo.
void Workspace::rememberGroup()
{
    if (!selectedGroup)
        return;
    std::erase_if(earlierGroups, [&](const GroupInOrder& then) { return areSamePlaces(then.order, knownOrder); });
    earlierGroups.push_back({knownOrder, *selectedGroup});
    if (earlierGroups.size() > EditorOptions{}.mostUndoSteps)
        earlierGroups.pop_front();
}

/// Undo and Redo give the group the places that it had in this order, also one that has left it since.
std::optional<PlaceRange> Workspace::groupInHistory() const
{
    const auto& order = editor.song().order;
    if (!selectedGroup || areSamePlaces(knownOrder, order))
        return selectedGroup;
    const auto then = std::ranges::find_if(
        earlierGroups, [&](const GroupInOrder& earlier) { return areSamePlaces(earlier.order, order); });
    return then == earlierGroups.end() ? group() : then->places;
}

void Workspace::followPlayback()
{
    sendPlayOptions();
    tellOfRefusal();
    const Playhead now = heard.heard();
    const bool isHeard = PlaybackOfSong::isHeard(now);
    const bool hasEnded = isPlayHeard() && !isHeard;
    if (hasEnded) {
        playing = false;
        turnedTo.reset();
        beginOrEndTake();
        playTriedChange();
        loopBeforeCopy.reset();
        followedInHistory.reset();
        waitAt({placeOfTag(editor.song().order, now.column), now.position.step});
    }
    if (isHeard)
        followTo(now);

    const bool isOtherNote = followNote();
    followSongInBackground();
    const bool otherPlays = isPlayingInBackground();
    const bool isOtherSong = std::exchange(toldBackground, otherPlays) != otherPlays;
    if (std::exchange(toldPlaying, playing) != playing || isOtherNote || isOtherSong)
        tellModeChanged();
    const PlayPosition position = playhead();
    if (std::exchange(toldPlayhead, position) != position)
        listeners.call([](Listener& listener) { listener.playheadMoved(); });
    if (hasEnded && now.state == PlayState::nothingToPlay)
        sayNothingToPlay();
}

/// The playhead of the song that is heard goes over this one too, wherever one looks in it.
void Workspace::followSongInBackground()
{
    if (isHeardInBackground())
        waitAt({shownPlace(), heard.heardInBackground().position.step});
}

/// Shows a column when playback enters it, and only then, so that another one can be looked at in the meantime.
void Workspace::followTo(const Playhead& now)
{
    if (std::exchange(followed, now.column) != now.column)
        hasEnteredColumn = true;
    // A column that was taken out of the song plays on to its end, but there is nothing to show of it.
    const auto place = placeOfTag(editor.song().order, now.column);
    if (!place)
        return;
    const bool jumpsFirst = now.command < jumpCommand || now.isJumpWaiting;
    if (jumpsFirst || isDragging() || isCarrying() || turnedTo || (isArmed() && !recordOn))
        return;
    // When the place on screen loops, playback follows the screen. If the screen also followed playback, which is
    // heard a moment late, the two could chase each other round.
    const bool screenLeads = looping && !group();
    if (std::exchange(hasEnteredColumn, false) && !screenLeads && !staysAtSlot() && !loopBeforeCopy)
        showPlace(*place, std::nullopt, MoveBy::playback);
    if (cursorFollows()) {
        const SlotPosition there{cursorPosition.track, now.position.step};
        carryCursorTo(there, SlotRect::single(there), MoveBy::playback);
    }
}

void Workspace::placeCursor(SlotPosition position, const SlotRect& newSelection)
{
    forgetPlaceOfCopy(); // Also when the cursor is there already: the person has chosen this place now.
    carryCursorTo(position, newSelection);
}

/// Paste begins at the cursor from now on.
void Workspace::forgetPlaceOfCopy()
{
    for (auto& clip : clipboards)
        if (clip)
            clip->from.reset();
}

void Workspace::carryCursorTo(SlotPosition position, const SlotRect& newSelection, MoveBy by,
                              const CellSelection* selection)
{
    const auto next = selection ? *selection : rectangle(newSelection);
    if (cursorPosition == position && selectedSlots == newSelection && cells == next)
        return;
    closeChord();
    const bool endsHalfDone = forgetHalfDone();
    cursorPosition = position;
    cells = next;
    selectedSlots = newSelection;
    if (isArmed() && by == MoveBy::hand)
        armingChanged();
    const bool isOtherNote = followNote();
    listeners.call([](Listener& listener) { listener.selectionChanged(); });
    if (isArmed() || endsHalfDone || isOtherNote)
        tellModeChanged();
}

/// Notes were written here, with the lowest one at the cursor. They are selected now, or the same tracks on the next
/// step if the cursor moves on.
void Workspace::selectWritten(const SlotRect& notes)
{
    if (toggles.isOn(Toggle::moveCursorAfterNote))
        moveCursorOn(notes);
    else
        placeCursor(cursorPosition, notes);
}

/// One step on. The selection keeps the tracks, so what comes next, such as Stop note, is for all of them.
void Workspace::moveCursorOn(const SlotRect& written)
{
    const WholeAction typing{*this, WholeAction::Kind::typing};
    const SlotPosition next = stepCursor(cursorPosition, 1);
    placeCursor(next, {.track = written.track, .step = next.step, .tracks = written.tracks, .steps = 1});
}

void Workspace::moveCursorBy(int steps)
{
    const SlotPosition next = stepCursor(cursorPosition, steps);
    placeCursor(next, SlotRect::single(next));
}

Workspace::WholeAction::~WholeAction()
{
    --workspace.actionsUnderWay;
    if (kind == Kind::typing)
        workspace.velocityFrom = workspace.noteForVelocity();
    else if (workspace.followVelocity())
        workspace.tellModeChanged();
}

/// The one rule for Velocity: whenever another note is at the cursor, it shows that note, whatever has led to it. Where
/// there is none, it stays as it is. While somebody types or records notes, it is what that person has chosen for the
/// next ones. So what a key has written does not change it, nor does Auto step, Stop note or the playhead.
/// Returns whether it shows another number now. Then the listeners still have to hear of it.
bool Workspace::followVelocity()
{
    if (actionsUnderWay > 0)
        return false;
    const auto now = noteForVelocity();
    if (std::exchange(velocityFrom, now) == now || !now || cursorFollows() || isRecording())
        return false;
    return std::exchange(nextVelocity, now->velocity) != now->velocity;
}

/// Nothing on the back.
std::optional<Workspace::NoteInSong> Workspace::noteForVelocity() const
{
    const auto note = showsBack() ? std::nullopt : noteAtCursor();
    const auto pattern = shownPatterns().patterns.at(static_cast<std::size_t>(rowOf(cursorPosition.track)));
    if (!note || !pattern)
        return std::nullopt;
    return NoteInSong{timesSongChanged, *pattern, cursorPosition, note->velocity};
}

/// For what goes to the note on purpose, also when it is the same one as before.
void Workspace::showVelocityOfNoteAtCursor()
{
    if (!cursorFollows())
        showVelocityOf(noteAtCursor());
}

void Workspace::showVelocityOf(const std::optional<Note>& note)
{
    if (showsBack())
        return;
    if (note && std::exchange(nextVelocity, note->velocity) != note->velocity)
        tellModeChanged();
}

/// Undoes or redoes something, and shows it.
std::optional<HistoryStep> Workspace::goThroughHistory(const std::function<std::optional<HistoryStep>()>& step)
{
    hold(nullptr);
    followSong(); // The last edit may be so new that nothing has told of it yet.
    const int before = shownPlace();
    const Column columnBefore = shownColumn();
    const auto songBefore = editor.snapshot();
    const bool watched = watchesPlayback() && !loopBeforeCopy; // Else it is on screen because it was selected.
    const bool heldEmptySlot = staysAtSlot() && !columnBefore.at(*chosenRow);
    const auto change = step();
    if (chord && !(change && (change->changesOnlyVelocity || haveSameNotes(*songBefore, editor.song()))))
        endChord();
    const juce::ScopedValueSetter<CopyStep> forTheStrip{stepNow, copyStepOf(change)};
    const juce::ScopedValueSetter<bool> untilItIsShown{isHistoryShown, change.has_value()};
    followSong(groupInHistory());
    if (!change)
        return std::nullopt;
    if (watched)
        followedInHistory = columnBefore.identity;
    else if (followedInHistory && (!playing || followedInHistory->tag() != followed))
        followedInHistory.reset();
    const auto& order = editor.song().order;
    const auto onScreen = findPlace(order, columnBefore.identity);
    const bool screenColumnGone = !onScreen;
    bool chosePlace = false;
    if (playing && screenColumnGone && !heldEmptySlot) {
        // Undo or Redo took away the column on screen, so show the column that plays.
        if (const auto place = placeOfTag(order, followed)) {
            showPlaceKeepingFollow(*place);
            chosePlace = true;
        }
    }
    if (!chosePlace) {
        if (change->place && identityAt(order, change->place)) {
            // The same patterns can be on screen at another place of the song. Then there is nothing to go to.
            if (order[static_cast<std::size_t>(*change->place)] != shownColumn())
                showPlaceKeepingFollow(*change->place);
            chosePlace = true;
        } else if (!watched || screenColumnGone) {
            // The place that is watched stays on screen while it is in the song, also when others have the same patterns.
            // When it is gone, its patterns can still play at another one.
            auto place = watched ? placeOf(order, columnBefore, before) : std::nullopt;
            if (!place) {
                place = placeThatCameBack(songBefore->order, order, onScreen.value_or(shownPlace()));
                if (place && playing) {
                    // A column that plays and came back with the group is shown instead of the first one that came back.
                    const auto played = placeOfTag(order, followed);
                    if (played && !findPlace(songBefore->order, order[static_cast<std::size_t>(*played)].identity))
                        place = played;
                }
            }
            if (place) {
                showPlaceKeepingFollow(*place);
                chosePlace = true;
            }
        }
    }
    if (!chosePlace && playing && followedInHistory && followedInHistory->tag() == followed
        && !findPlace(songBefore->order, *followedInHistory)) {
        // A column that plays had left the song and this step brought it back while the screen was following it.
        if (const auto place = findPlace(order, *followedInHistory)) {
            showPlaceKeepingFollow(*place);
            chosePlace = true;
        }
    }
    if (!chosePlace) {
        // Undo and Redo keep the same column on screen while it is still in the song, also when stopped.
        if (const auto place = findPlace(order, columnBefore.identity))
            showPlaceKeepingFollow(*place);
    }
    if (shownPlace() != before)
        endChord(); // Its next key would write into a column that is not on screen any more.
    selectSourceOrCopy(change->number);
    const Column& now = shownColumn();
    const bool hasArranged = !change->place && now.identity == columnBefore.identity && now != columnBefore;
    listeners.call([hasArranged](Listener& listener) { listener.historyLedHere(hasArranged); });
    return change;
}

void Workspace::movePlayheadTo(int step)
{
    const PlayPosition wanted{shownPlace(), step};
    if (loopBeforeCopy && canPlay(editor.song(), wanted))
        showPlace(shownPlace());
    if (playing)
        jump(wanted.place, [&] { return engine.jumpTo(wanted); });
    else
        waitAt(wanted);
    followPlayback();
}

/// Nothing stands before the first step, so backwards it begins at the end, as Play does from there.
PlayPosition Workspace::whereToStartAgain() const
{
    const Song& song = editor.song();
    const PlayPosition start = startOfSong(song);
    if (!isReversed())
        return firstPlayable(song, start, {}).value_or(start);
    constexpr int beforeAll = -1; // Backwards, the last place comes after it.
    const PlayOptions options{.loopPattern = looping, .group = loopedPlaces()};
    return nextPlayable(song, beforeAll, options, PlayDirection::backwards).value_or(start);
}

void Workspace::startPlaying()
{
    const Song& song = editor.song();
    const PlayOptions options = playOptions();
    // With Reverse, Play goes from the very first step to the end of the song, whatever the toggle says.
    const bool startsWithPattern =
        toggles.isOn(Toggle::playFromPatternStart) && !isVeryFirst(song, waitingPlayhead, options);
    const auto from = startsWithPattern ? PlayFrom::patternStart : PlayFrom::whereItStopped;
    const PlayPosition start = choosePlayStart(from, shownPosition(), waitingPlayhead, direction());
    // While the other song plays, the engine goes on with its next step, whatever this says.
    const PlayPosition withOtherSong{shownPlace(), waitingPlayhead.step};
    const auto firstStep = isPlayingInBackground() ? firstPlayable(song, withOtherSong, options, direction())
                                                   : firstOfPlay(song, start, options, direction());
    if (!firstStep)
        return sayNothingToPlay();
    if (armedSlot() || soundInNote || (chosenPresetPress != Press::none && chosenPresetPress != shortPresetPress))
        engine.setSong(editor.snapshot()); // Play begins with the settings in the song.
    if (!sendPlayOptions() || !endPreviewsAndPlay(*firstStep)) {
        playTriedChange();
        return sayEngineIsBehind();
    }
    sweepStarts.clear();
    playing = true;
    wasPlayedLast = true;
    background.wasPlayedLast = false;
    beginOrEndTake();
    heldColumn.reset();
    waitAt(*firstStep);
    if (const auto column = identityAt(editor.song().order, firstStep->place))
        followed = column->tag();
    followedInHistory.reset();
    hasEnteredColumn = true;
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
    heldColumn.reset(); // The music comes to the screen, or goes on with it.
    if (std::exchange(turnedTo, std::nullopt))
        sendPlayOptions(); // After the jump, or the column that plays could end in between and go on without it.
    jumpCommand = engine.commandsSent();
    rememberGoal(place);
    if (take)
        take->jump();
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
    if (!findPlace(order, *goal))
        say("Playback did not go there, because that position is no longer in the song.");
}

/// Does both or neither. The previews end first, because the song's first note could glide from one.
bool Workspace::endPreviewsAndPlay(const PlayPosition& start)
{
    const std::array previews{slotPress, stepPress, chosenPresetPress, beatPreviews};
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
    rememberGoal(start.place);
    return true;
}

bool Workspace::stopPlaying(bool otherGoesOn)
{
    if (!playing)
        return true;
    // The other song can be about to take over from this one, and nobody hears yet whether it has.
    const bool endsBoth = !otherGoesOn && background.wasPlayedLast && goesOnInBackground();
    const bool isSent = otherGoesOn ? engine.stopOnlyThis() : endsBoth ? engine.stopBoth() : engine.stop();
    if (!isSent)
        return false;
    background.playing = background.playing && !endsBoth;
    waitAt(playhead());
    playing = false;
    turnedTo.reset();
    beginOrEndTake();
    playTriedChange();
    loopBeforeCopy.reset();
    followedInHistory.reset();
    followPlayback();
    return true;
}

/// Leaves the playhead here while nothing plays, unless the song has no such place.
void Workspace::waitAt(const PlayPosition& position)
{
    const auto place = identityAt(editor.song().order, position.place);
    if (!place)
        return;
    waitingPlayhead = position;
    waitingPlace = place;
}

Press Workspace::holdNotes(const SlotRect& slots)
{
    const Press press = held.newPress();
    for (int track = slots.track; track < slots.track + slots.tracks; ++track)
        if (const auto note = noteAt({track, slots.step}))
            held.sound(press, track, *note, layerBesideSong());
    return press;
}

Press Workspace::holdNote(int track, const Note& note)
{
    const Press press = held.newPress();
    held.sound(press, track, note, Layer::main);
    return press;
}

/// While the song plays, tapped notes and chosen presets sound beside it, so that the song loses nothing.
Layer Workspace::layerBesideSong() const
{
    return playing ? Layer::preview : Layer::main;
}

/// Whether the song plays, and the column that is heard now has audible notes of this instrument.
bool Workspace::isHeardInSong(InstrumentNumber instrument) const
{
    const auto place = playing ? playhead().place : std::nullopt;
    const Song& song = editor.song();
    return place && hasAudibleNotesOf(instrument, song, song.order.at(static_cast<std::size_t>(*place)));
}

/// With the instrument that it plays there.
std::optional<Note> Workspace::noteAt(SlotPosition position) const
{
    const Note* stored = std::get_if<Note>(&shownSlot(position));
    if (!stored)
        return std::nullopt;
    Note note = *stored;
    note.instrument = instrumentOn(editor.song(), position.track, note);
    return note;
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
