#pragma once

#include "../grid/HeardPlayhead.h"
#include "../options/Toggles.h"
#include "ArpKeys.h"
#include "CellSelection.h"
#include "ChordTracks.h"
#include "CopyStep.h"
#include "HalfDone.h"
#include "HeardControls.h"
#include "HeardPlace.h"
#include "HeardSteps.h"
#include "HeldNotes.h"
#include "KeyTouch.h"
#include "MousePress.h"
#include "PlaceGroup.h"
#include "RecordedKeys.h"
#include "SideCommands.h"
#include "SongAside.h"
#include "WaitingKeys.h"
#include "WrittenChord.h"
#include "core/edit/Editor.h"
#include "core/edit/Selection.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/Take.h"
#include "synth/engine/LiveEngine.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace iconsequence {

/// A slider that is being dragged, or the grid while the wheel turns over a note. Null for any other edit.
using HeldSlider = const juce::Component*;

/// How the song plays from right to left.
enum class Reverse {
    off,
    notes, ///< In the other order, each with its normal sound.
    sound, ///< The finished sound, as a tape that runs backwards.
};

/// Tells which patterns are on screen, to notice when others are. Only good for comparing.
struct ShownPatterns {
    Identity column;
    std::array<std::optional<Identity>, rowCount> patterns;

    /// Whether all of these are still in their rows. A row that had no pattern can have got one since, as from a key
    /// that was recorded there.
    bool areStillIn(const ShownPatterns& now) const
    {
        const auto isKept = [](const auto& then, const auto& pattern) { return !then || then == pattern; };
        return column == now.column && std::ranges::equal(patterns, now.patterns, isKept);
    }

    friend bool operator==(const ShownPatterns&, const ShownPatterns&) = default;
};

/// What the Workspace knows about the playback of one of the two songs in the engine.
struct PlaybackOfSong {
    std::optional<PlayOptions> engineOptions = PlayOptions{}; // Empty when we cannot know them.
    /// From the moment the engine accepts Play until it accepts Stop, or runs out of steps to play. It stays on in the
    /// background, so ask goesOnInBackground().
    bool playing = false;
    bool wasPlayedLast = false;    // Of the two songs, this one got the latest Play.
    std::uint64_t playCommand = 0; // The last Play. What is heard from before it is out of date.
    std::uint64_t jumpCommand = 0; // The last jump. What is heard from before it does not change the screen.
    std::optional<Identity> goal;  // The place in the order that the last Play or jump went for.
    std::uint32_t followed = 0;    // The tag of the column that was heard last, since Play.
    bool hasEnteredColumn = false; // Playback has, and it is not on screen yet because of a drag.
    HeardSteps heardSteps;

    /// Whether this playhead, which is heard now, shows what the last Play has led to.
    bool isUpToDate(const Playhead& now) const { return playing && now.command >= playCommand && !now.isTakingOver; }
    bool isHeard(const Playhead& now) const { return isUpToDate(now) && now.state == PlayState::playing; }
};

/// What the grid, the note tools and the piano keys share, and that is not part of the song: where the
/// cursor is, what is selected, which column of the song is shown, and how the next note will be written.
///
/// It draws nothing and holds no editing rules. Each action asks the core to change the song, then puts
/// the cursor and the selection where they belong. Use it from the screen's thread only.
///
/// Its listeners do not hear about changes to the song itself. AppContext::songChanges tells those.
///
/// Playback starts, stops and jumps only through here, never straight through the engine, because this knows
/// which command it is waiting to hear. When the engine has no room for one, playback goes on as it was, and a
/// message says so.
class Workspace final : private juce::ChangeListener, private StateOfSong, private PlaybackOfSong {
public:
    Workspace(Editor&, LiveEngine&, HeardPlayhead&, juce::ChangeBroadcaster& heardChangesToFollow,
              juce::ChangeBroadcaster& songChangesToFollow, const Toggles&);
    ~Workspace() override;

    // The column on screen, with its patterns below each other. Always one that is in the song, also right after an
    // edit. Places in the song's order count from 0.
    int shownPlace() const;
    const Column& shownColumn() const;
    /// What its tracks hold. This makes a copy, so ask once for many slots.
    SlotGrid shownSlots() const { return slotsOf(editor.song(), shownColumn()); }
    /// Good until the next edit.
    const Slot& shownSlot(SlotPosition) const;
    ShownPatterns shownPatterns() const;
    /// Does nothing when the song has no such place. The cursor and the selected row stay.
    void showPlace(int place);

    // What the arranger has selected: the whole column on screen, or one slot of it. The slot can be empty.
    /// Counted from 0. Empty while the whole column is selected, as in a song that has just been opened.
    std::optional<int> selectedRow() const { return chosenRow; }
    /// The selected slot, or nothing while the whole column is selected.
    std::optional<OrderSlot> selectedSlot() const;
    /// Shows this place and selects one slot of it, or the whole column. The note cursor stays.
    void selectInOrder(int place, std::optional<int> row);
    /// The same for what was just put into the song. When it lies outside the group, DELETE no longer takes out the
    /// group.
    void selectNew(int place, std::optional<int> row);
    /// Selects a copy that a right click has just placed, leaving the current loop and what DELETE takes out as they
    /// were. Undo selects its source again.
    void selectRightClickCopy(OrderSlot, OrderSlot source);
    /// Takes out the selected pattern and selects its source, like Undo, if it is a copy that a right click has just
    /// made. Returns false if it is not, if something else has been selected since, or if the source has gone.
    bool takeOutCopy(const Command&, HeldSlider = nullptr);
    /// Like selectInOrder(), but for a pattern that was dropped there. The screen does not stay at it.
    void selectDropped(OrderSlot);
    /// The same for a tap. From then on, DELETE takes out the group if the place lies in it, and otherwise what is
    /// selected.
    void selectByTap(int place, std::optional<int> row);
    /// The screen stays at an empty slot that was tapped while the song plays, until something is in it. So NEW goes
    /// where the person tapped. It also stays at a copy placed by right click, so the next right click copies that one.
    bool staysAtSlot() const;

    /// For a tap on the number of a column: shows it and selects it as a whole. While the song plays, playback goes there
    /// when the step that plays now ends, and keeps its place in the pattern. Ends the group, unless the place lies
    /// in it.
    void goToPlace(int place) { goTo(place, std::nullopt); }
    /// The same for a tap on one slot of a column.
    void goToSlot(OrderSlot slot) { goTo(slot.place, slot.row); }
    /// For the mouse wheel over the numbers: shows a column and keeps the selected row, also where it is empty. While
    /// the song plays, playback follows once the wheel has rested. If the column that plays ends before that, the one
    /// on screen comes next.
    void turnTo(int place);
    /// For a movement of the wheel that does not reach another column. The wheel has not rested, so playback waits on.
    void keepTurning();
    /// The selected places. Through every edit of the order they stay the same positions.
    std::optional<PlaceRange> group() const;
    /// The group that DELETE takes out: the group while it was chosen last, otherwise nothing.
    std::optional<PlaceRange> groupToDelete() const;
    /// Empty to select none. DELETE takes out a new group. When it only replaces another, DELETE stays as it was.
    void setGroup(std::optional<PlaceRange>);
    /// Says where the group is after a drag that could be seen in two ways. It stays the group that was selected, so
    /// Undo gives it back the places that it had.
    void correctGroup(const PlaceRange&);

    /// Opens another song and starts afresh: first column, all of it or this row selected, cursor at the top left,
    /// stopped.
    /// Lets go of every note that is held. On an Error the open song stays as it was, and so do playback and the held
    /// notes. That also happens when the engine refuses to stop.
    Status openSong(Song, std::optional<int> selectedRow = std::nullopt);
    /// Puts the other song in view just as it was left, and the open one aside in its place. Nothing that is heard
    /// changes: a song that plays goes on in the background. When it comes back, its column on screen is the one that
    /// is heard then, if the screen went along with the music before.
    ///
    /// Both songs share the cursor, the selected slots, what copy() holds and the step of the playhead. What a hand has
    /// begun ends in the song where it belongs, such as a drag, a chord or a recording. Record is off then.
    void swapSong(SongAside&);
    /// Opens another song in place of the one that is not in view, and starts it afresh as openSong() does. The one in
    /// view goes on. On an Error the other one stays as it was, and plays on.
    Status openAside(SongAside&, Song, std::optional<int> selectedRow = std::nullopt);
    /// Whether the song that is heard is the one that is not in view. After Play in this one, that one goes on to the
    /// end of its step. Until then, both this and isPlaying() are true.
    bool isPlayingInBackground() const;
    /// The same, once the ears have got to its last Play. Then heardInBackground() of HeardPlayhead moves the playhead
    /// in this song too.
    bool isHeardInBackground() const;
    /// Stops the song that is not in view, or takes back the Play that waits there.
    void stopInBackground();

    // The two sides of the patterns. The cursor and the selection are the same on both. Copying, moving and erasing work
    // on the side in view, and so does Glide. On the back, slots and steps are silent, keys sound but write nothing, and
    // what belongs only to notes does nothing, such as a pitch, a stop or END.
    PatternSide side() const { return sideInView; }
    /// Ends a chord, as if its keys had gone up. Does nothing while isDragging(). Undo and Redo go to the side that they
    /// change, and another song begins with its notes.
    void showSide(PatternSide);
    /// What a slot holds on the side in view.
    SideSlot shownContents(SlotPosition) const;
    /// The whole back, as automationOf() gives it.
    Automation shownAutomation() const { return automationOf(editor.song(), shownColumn()); }
    /// Puts an automation note there that changes nothing yet, unless there is one, and selects it. Only on the back.
    void putAutomationNote(SlotPosition);

    // Automation notes and the controls. While one automation note is selected and the song is stopped, the controls show
    // what it changes. Those belong to the note, so moving one of them changes the note. All others belong to the song.
    // With Write on, the automation side records control changes and the notes side records keys.
    bool isArmed() const { return showsBack() && writing; }
    void setArmed(bool on)
    {
        if (showsBack())
            setWriting(on);
    }
    /// Another number whenever a note is armed or not armed any more. What a hand began before that was meant for
    /// something else, so the rest of it must go nowhere.
    int armings() const { return timesArmed; }
    /// Another number whenever a song has opened or the other of two has come into view. It can have the same
    /// instruments, but what a hand began before that was not meant for it.
    int songsShown() const { return timesSongChanged; }
    /// Another number after each Undo and Redo.
    int historySteps() const { return timesInHistory; }
    std::optional<SlotPosition> armedSlot() const
    {
        return isArmed() && selectedAutomationNote() ? std::optional(cursorPosition) : std::nullopt;
    }
    /// The note whose changes the controls show: the armed one, or the selected one while the song is stopped.
    std::optional<AutomationNoteAt> noteOnControls() const;
    /// The settings of the song, and over them what that note changes. This is what a hand on a control changes. The
    /// keys sound as an armed note has it while the song is stopped, and never as a selected one has it. Good until the
    /// song or the note is another one.
    const Song& songWithNote() const;
    /// What the controls show. While the song plays and no note is armed, that is what is heard: the settings of the
    /// song, and over them what automation has made of them. This is for the screen alone. Whatever saves or copies
    /// something takes it from the song. Good until the next edit or screen refresh.
    const Song& songOnControls() const;
    /// The same, but it leaves out what an armed or a selected note changes: what is heard while the song plays, and
    /// otherwise the song.
    const Song& songAsHeard() const;
    /// Moves a control by hand, in the song or in the note that noteFor() gives. See change() about the slider.
    bool moveControl(const ControlName&, const ControlValue&, HeldSlider = nullptr);
    /// The same with the value that the song has already. The song stays as it is, but while an automation note lets
    /// another one be heard, this brings back the one of the song.
    void keepByHand(const ControlName&);
    /// Whether an automation note lets another value be heard by now, maybe while a hand is on the control.
    bool isChangedInPlay(const ControlName& control) const { return playing && heardControls.isChanged(control); }
    /// For the controls that move while the song plays: keep what this returns for as long as they are in view, and
    /// listen to heardControlsMoved().
    HeardControls::Token showInPlay(HeardControls::Part part) { return heardControls.show(part); }
    /// The same for as long as a hand is on a control. Automation does not move it on screen meanwhile.
    HeardControls::Token keepStill(const ControlName& control) { return heardControls.hold(control); }
    /// Call it once per screen refresh, after `heard` is up to date.
    void refreshHeardControls(HeardPlayhead::Clock::time_point now);
    /// What the note on the controls gives to this one. None also when there is no such note.
    std::optional<ControlValue> valueInNote(const ControlName&) const;
    /// The note that a hand on this control changes. None when that changes the song. When this has become another one
    /// since the hand began, the rest of its movement was meant for something else and must go nowhere.
    std::optional<AutomationInput> noteFor(const ControlName&) const;
    /// The note on the controls does not change this one any more, so it shows what the song has. Returns whether the
    /// note did change it.
    bool takeOutOfNote(const ControlName&, HeldSlider = nullptr);
    /// The same for several in one step to undo. Returns whether the note did change any of them.
    bool takeOutOfNote(const std::vector<ControlName>&, HeldSlider = nullptr);
    /// The same for the note at the cursor, armed or not.
    void takeOutOfNoteAtCursor(const ControlName&);
    /// For something that a person changes and that an automation note cannot hold. While one is armed, says so and
    /// returns true. Then the song must stay as it is, because nobody meant that.
    bool refusesWhileArmed();
    /// The same for a value of this control that no note can hold. Also when the note is only selected.
    bool refusesInNote(const ControlName&);

    // Cursor and selection. The cursor always lies inside the selection.
    SlotPosition cursor() const { return cursorPosition; }
    SlotRect editSlots() const;
    const CellSelection& selectedCells() const { return cells; }
    void selectCells(const CellSelection&);
    const SlotRect& selection() const { return selectedSlots; }

    /// A press on a slot. If that toggle is on, sounds its note until letGoOfNotes(), and changes nothing else.
    /// While the song plays, this and whatever else the grid lets hear sounds beside it, on the note's own track.
    void hearSlot(SlotPosition);
    /// The same whatever the toggle says. For the wheel, which has just changed the pitch of this note.
    void soundSlot(SlotPosition);
    /// For a drag that will give these notes new pitches: sounds the first one, which is under the pointer, until
    /// letGoOfNotes(). Until setDragging(false), the song also plays all of them at these pitches, through any edit,
    /// unless the first one has gone. The open song stays as it is.
    /// With `insteadOfStop`, the first slot holds a stop, and the drag turns it into this note.
    void tryPitches(const std::vector<NotePitch>&, const std::optional<Note>& insteadOfStop = std::nullopt);
    /// For a drag that will empty these slots, which are on one track. Until setDragging(false), the song plays without
    /// what is in them, through any edit. The open song stays as it is.
    void tryErasing(const SlotRect&);
    /// Ends what hearSlot(), soundSlot() or tryPitches() sounds. For a press that turns into a drag, and for the wheel.
    void letGoOfNotes();
    /// Sounds the note in this slot for a beat, for a preview. Slots without a note stay silent.
    void soundSlotForABeat(SlotPosition);
    /// The press ended on the same slot, so it was a tap: puts the cursor there, selects it alone, moves the
    /// velocity slider to a tapped note's loudness, and if their toggles are on, switches to the note's instrument
    /// and moves the playhead. A stop counts as the note that it ends for the instrument. The instrument stays when a
    /// key was held, so that the tap was not plain, or when several notes were selected and this is among them. Silent.
    void tapSlot(SlotPosition, bool isPlain = true);
    /// Selects a rectangle, such as SlotRect::spanning() while dragging. The cursor goes to its top left.
    void select(const SlotRect&);
    void selectWriteTrack(int track); ///< The Mixer keeps the step and Write when the track changes.
    void selectTrack(); ///< The cursor's whole track. The cursor stays.
    void selectAll();   ///< All tracks. The cursor stays.
    /// If that toggle is on, the notes in the new step sound for a beat, but only while stopped. While isSelecting(),
    /// this and pressStep() move its second corner instead of the cursor.
    void stepBack() { step(-1); }
    void stepForward() { step(1); }
    /// The same for a button that can be held down: the notes sound until letGo().
    Press pressStep(int steps);

    /// A piano key goes down: sounds nextNote() until letGo(), on a track that no other held key has. When there is none
    /// left, the key is silent, and this returns Press::none. ChordTracks says which tracks there are.
    /// While writing is on, it also writes the note, unless something is dragged on the grid. All keys that are held
    /// together write on one step, in the order of their pitches. They are one undo step. When the last one goes up,
    /// the cursor moves on if that toggle is on. After any other edit that touches more of a note than its velocity, a
    /// move of the cursor or a new selection, the next key begins a new chord.
    /// A key that comes while others are held may be the next note of a melody instead, which WaitingKeys decides. So it
    /// is heard at once, but only written when that is known, a moment later at most. Then it begins the next chord, or
    /// is one more note of this one. When all tracks are taken, it cannot be heard before that either.
    /// `slidFrom` is what the same finger lets go of next, so that it stays on its track. When the current number has no
    /// instrument, nothing changes, a message says why, and this returns `slidFrom`, which the finger still holds.
    /// A velocity of its own leaves velocity() as it is, unless the cursor stays on the new note.
    /// With Arp on, the keys that are held together are one arp note instead, on the cursor's track. A key that may be
    /// the next note of a melody sounds alone there until that is known. The first key decides whether Arp counts.
    /// While isRecording(), each key writes on the step where it is heard: see Take. Only those that come together
    /// share a step. RecordedKeys gives each held key a track, and when the cursor has gone to another track, the next
    /// key lets go of those before it. With Arp on, a key that comes while others are held writes the arp note of all of
    /// them on its own step.
    Press pressKey(Pitch, Press slidFrom = Press::none, const KeyTouch& = {});
    /// Pads keep separate tracks even at the same pitch. Track Lock gives each pad its own track.
    Press pressPad(PadNumber, Pitch, const KeyTouch& = {});
    /// Sounds a note on the cursor's track until letGo(), and writes nothing. For trying out a sound.
    Press pressNote(const Note&);
    /// Ends the notes of one press, except on tracks where a later press sounds by now. `when` is now, unless the key
    /// knows better.
    void letGo(Press, std::optional<LiveEngine::Clock::time_point> when = std::nullopt);
    /// The keys that are down now belong together, also one that has just come. Call this before something other than a
    /// hand lets go of all of them.
    void holdTogether();
    /// The arp note that the held keys make, as it is written, or nothing while fewer than two belong together.
    std::optional<Note> heldArpNote() const;
    /// For tests, which move the time by hand.
    std::function<WaitingKeys::Time()> keyClock = [] { return LiveEngine::Clock::now(); };
    /// For tests: what the screen does not show about waiting keys, the chord and the undo group.
    bool hasWaitingKeys() const { return !waitingKeys.isEmpty(); }
    bool hasOpenChord() const { return chord.has_value(); }
    bool hasOpenUndoGroup() const { return chord.has_value() || heldSlider != nullptr || take.has_value(); }
    bool hasHeldNoteOwners() const { return held.hasOwners(); }

    /// Call with true when a finger or the mouse comes down on the grid, and with false when it lets go, after
    /// tapSlot() or dropSelection(). In between, playback does not switch the column on screen. It catches up
    /// afterwards. Letting go also ends the sound of hearSlot(), and what tryPitches() and tryErasing() do.
    void setDragging(bool, HeldSlider graph = nullptr);
    /// Whether something is held on the grid, or half done. Buttons outside the grid that edit, or change the selection,
    /// do nothing while this is true.
    bool isDragging() const { return gridIsHeld || isHalfDone(); }
    /// Only the first of the two.
    bool isGridHeld() const { return gridIsHeld; }

    /// The Mixer covers the grid. Grid edits are off, but Write, recording, Undo and Redo still work.
    void setGridCovered(bool);
    bool isGridCovered() const { return gridIsCovered; }
    /// For those buttons. Some of them need more than this.
    bool canEditNotes() const { return !isHalfDone() && !gridIsCovered; }

    // Clone and Select. After one press they are half done, and never both. All else then waits as during a drag, and
    // the screen stays at its column. They end without changing anything with cancelHalfDone(), with a press on the
    // other button, and when the cursor, the selection or the column on screen changes. Neither button does anything
    // while the grid is held.
    bool isHalfDone() const { return halfDone.has_value(); }
    void cancelHalfDone();
    /// Whether a note or a stop is selected, or an automation note on the back.
    bool canClone() const;
    /// Takes a copy of the selected slots onto the pointer. The next press puts it away.
    void pressClone();
    bool isCloning() const { return isHalfDone() && std::holds_alternative<CopyOnPointer>(halfDone->what); }
    /// Places the copy right beside the selection, one track or step in this direction being its whole height or width.
    /// The rest is as in cloneToTheRight(), and Clone is over. Goes on waiting when no note or stop would fit. Does
    /// nothing unless isCloning(), or while the grid is held.
    void placeCloneBeside(SlotDistance direction);
    /// Opens a selection at the cursor. The next press selects its box.
    void pressSelect();
    bool isSelecting() const { return openSelection() != nullptr; }
    /// Puts the second corner of the open selection there. Does nothing unless isSelecting().
    void setSecondCorner(SlotPosition);
    /// Moves it this far, or up to the edge of the grid.
    void moveSecondCorner(SlotDistance);
    /// Null unless isSelecting().
    const OpenSelection* openSelection() const
    {
        return halfDone ? std::get_if<OpenSelection>(&halfDone->what) : nullptr;
    }

    void beginPatternSelection();
    const OpenPatternSelection* openPatternSelection() const
    {
        return halfDone ? std::get_if<OpenPatternSelection>(&halfDone->what) : nullptr;
    }

    /// What the Move/Copy button is set to. Move at first.
    DragAction dragAction() const { return chosenDragAction; }
    void setDragAction(DragAction);
    /// Drops the selection, or a copy of it, this far away or as far as the grid allows. The selection goes
    /// with it, and the cursor to its top left. While dragging, show it at limitToGrid(selection(), distance).
    /// Call this once, at the end. Pass dragAction() as it was when the drag began, or copy when a modifier key
    /// asks for that.
    void dropSelection(SlotDistance, DragAction);

    // Notes at the cursor
    /// Whether keys write notes on the front or controls write automation on the back. On at first.
    bool isWriting() const { return writing; }
    void setWriting(bool);
    /// Whether the round record button is on. Off at first.
    bool isRecordOn() const { return recordOn; }
    void setRecordOn(bool);
    RecSnap recSnap() const { return snap; }
    void setRecSnap(RecSnap choice) { snap = choice; }
    /// Whether keys are written on the steps where they are heard: while the notes play with isWriting() and
    /// isRecordOn(), and the notes are in view. All that changes the song from then on is one undo step, until the last
    /// note or stop that waits for its step is written.
    bool isRecording() const { return wantsToRecord() && reverseNow != Reverse::sound; }
    /// Whether every change to the song goes into the undo step of a recording now, also while its last note still waits.
    bool hasOpenTake() const { return take.has_value(); }
    /// Turns Record off and writes at once what still waits, where the song would go next. The music goes on.
    void finishRecording();
    /// Looks which steps have begun, and writes what waits for them. It happens by itself every few milliseconds, so
    /// only tests call it.
    void hearSteps();
    /// What a key writes and sounds now: this pitch with the current instrument and velocity.
    Note nextNote(Pitch) const;
    /// What a stop in this slot becomes when a drag turns it into a note: nextNote() at the pitch of the nearest note
    /// before it on its track, or at middle C. When the current number has no instrument, there is none, and a message
    /// says why.
    std::optional<Note> noteInsteadOfStop(SlotPosition);
    /// Writes nextNote() at the cursor, whether or not writing is on.
    void enterNote(Pitch);
    /// Ends a whole chord: a stop on each selected track, all of them on the step of the cursor. If keys are writing
    /// just now, their chord is over first, as if they had gone up. So it is selected, and all of it gets a stop. The
    /// break of enterBreak() goes only to the track of the cursor.
    void enterStop();
    void enterBreak();
    std::optional<Note> noteAtCursor() const;
    std::optional<Note> noteForOffset() const;
    /// For the next note, and what the slider shows: the velocity of the note at the cursor, as soon as another one is
    /// there. On any other slot it stays as it is. It also does while somebody types or records notes, because it is
    /// what that person has chosen for the next ones: when Auto step goes on to an old note, and while cursorFollows().
    Velocity velocity() const { return nextVelocity; }
    /// Also changes the note at the cursor, or every selected note when that toggle is on. An open chord goes on with
    /// its new velocities, and a key that waits keeps its own. While cursorFollows(), it is only for the next note. See
    /// change() about the slider.
    void setVelocity(Velocity, HeldSlider = nullptr);
    void setOffset(NoteOffset, HeldSlider);
    /// Ends the hold of the slider. Every note that it has changed gets back the velocity it had, without an undo step.
    /// The next note gets the one from before the drag, unless there is a note at the cursor. When a key has written a
    /// note meanwhile, this takes back only what the slider has changed since.
    void takeBackVelocity(Velocity beforeDrag, HeldSlider);
    /// The arp note at the cursor, if there is one that somebody chose. None on the back and while cursorFollows().
    std::optional<Note> chosenArpNote() const;
    /// Changes one of the ArpPitches of that note but the first, or of every selected arp note when the toggle for
    /// velocity is on. Nothing means Off. Plain notes stay as they are. See change() about the slider.
    void setArpPitch(std::size_t which, std::optional<int> semitones, HeldSlider = nullptr);
    /// Ends the hold of the slider. Every note that it has changed is as it was before, without an undo step.
    void takeBackSlider(HeldSlider);
    /// Glide follows the cursor note, or the first selected note when the cursor is empty.
    std::optional<bool> glideAtCursor() const;
    void setGlideAtCursor(bool);
    /// The current instrument, which new notes get. In Instrument Track Lock Mode, it is that of the cursor's track. A
    /// selected automation note can open another one, which stays open for as long as the back is in view, unless a
    /// person chooses one.
    InstrumentNumber instrument() const { return currentInstrument; }

    /// A pad can open its sound without selecting its track or changing what Piano plays.
    InstrumentNumber instrumentForEditing() const;
    std::optional<PadNumber> targetedPad() const { return padTarget; }
    void targetPadSound(std::optional<PadNumber>);
    /// Silent. In that mode, it moves the cursor to the track of this instrument, unless isDragging(). The cursor stays
    /// with an automation note that is armed or on the controls, because that can change any instrument.
    void setInstrument(InstrumentNumber);
    /// Lets a waveform be heard that was just chosen: this note, on the cursor's track, for half a second. Silent
    /// while the song plays, and while something is held on that track, so that a choice never disturbs either. When a
    /// selected automation note is on the controls, the sound is as they show it.
    void hearChosenWaveform(const Note&);
    /// The same for a preset, but this one may sound beside the song while that plays. It is silent then when the
    /// column that is heard plays notes of its instrument, because those let it be heard. Not when it is chosen again.
    void hearChosenPreset(const Note&, bool isChosenAgain = false);

    // A list press tries a sound before the click commits the choice.
    using PresetSource = std::variant<InstrumentNumber, std::reference_wrapper<const Instrument>>;
    Press holdPreset(Note, PresetSource, bool isChosenAgain);
    void releasePreset(Press);

    // The selected slots
    /// Whether at least one of them holds a note that was chosen, see cursorFollows(). On the back, none does.
    bool isNoteSelected() const { return !cursorFollows() && selectedNotes() > 0; }
    bool isAnythingSelected() const; ///< The same for anything on the side in view.
    void clear();
    /// For Backspace: empties what touches the left edge of the selection, one step wide and on the same tracks, and
    /// selects only that. The selection moves on also when nothing was there. At the first step it does nothing.
    /// A chord whose keys are held is over first, as if they had gone up.
    /// Undo then selects what was selected before, and Redo what was erased, unless something else has been selected
    /// since. More calls that have found nothing to erase do not count as that.
    void eraseToTheLeft();
    /// How red the frame of the selection is after clear() or eraseToTheLeft() has erased something: 1 at first, and
    /// then down to 0. It is 0 at once when anything else changes the song, the selection or the pattern on screen.
    float redness() const;
    /// For Shift with an arrow key: moves what is selected this much further and writes it at once, so that a playing
    /// song is heard with it. What it only passes over comes back. All of it is one step to undo, until dropCarried().
    /// Until then the keys only sound, and the column stays on screen. It stops at the edges of the grid. It does
    /// nothing when only empty slots are selected, while a finger holds the grid or Clone or Select waits, and while
    /// something covers the grid.
    /// A chord whose keys are held is over first, as if they had gone up.
    void carrySelection(SlotDistance further);
    /// Shift is up: what was carried stays where it is now. Another change to the song or the selection has ended it too.
    void dropCarried();
    /// Puts back what has been carried since Shift went down, without a step to undo.
    void putCarriedBack();
    bool isCarrying() const { return carried.has_value(); }
    /// The slots that it has left, or none when it is where it was.
    std::optional<SlotRect> carriedFrom() const;
    void cut();
    void copy();
    void copyPatternNotes(int row);
    bool wrapsPaste() const { return wrapPaste; }
    void togglePasteWrap();
    /// What was copied on one side cannot be pasted on the other. Each keeps its own.
    bool canPaste() const { return copied().has_value(); }
    /// At the cursor, which then moves right by the width of the block. When the other song has come into view since
    /// copy(), the first time is where the copy was taken, until the person moves the cursor or the selection.
    void paste();
    /// Places a copy of the selected slots with its top left here, by the rules of paste(), and selects the part that
    /// fits on the grid. A single note sounds for a beat. Does nothing when neither a note nor a stop is selected. The
    /// selection stays when none of them fits. What copy() holds stays as it is.
    /// Undo then selects what was selected before, and Redo the copy, unless something else has been selected since.
    void copySelectionTo(SlotPosition topLeft);
    /// Copy the selection here, or copy this slot back to an empty selection.
    void copyNotesAt(SlotPosition slot);
    /// Does copySelectionTo() right behind the selection, over what is there, also an END mark. So the next call goes
    /// on to the right. Does nothing during a drag, or when no note or stop would fit.
    void cloneToTheRight();
    bool canCloneToTheRight() const;
    void transpose(int semitones);
    void rotate(int steps);      ///< Right when positive.
    void setInstrumentOfNotes(); ///< Gives every selected note the current instrument.

    // Changing the song
    /// Makes one edit, or tells the listeners why it cannot be made. Every edit that can happen while a slider
    /// is held must go through here. Each is an undo step of its own, except that what one slider changes while
    /// it is held is one step, up to an edit from anywhere else.
    /// While an edit touches no note, such as the tempo or a control of an instrument, an open chord goes on, and a key
    /// that waits still waits. The notes before the edit and the notes after it are then undo steps of their own.
    bool change(const Command&, HeldSlider = nullptr);
    /// Follow Velocity after both the order change and the selection of the moved column.
    [[nodiscard]] auto movingColumn() { return WholeAction{*this}; }
    /// Call it when a slider is held, already before its first change.
    void hold(HeldSlider);
    /// False once anything but a key has changed the song, or another slider is held.
    bool isHeld(HeldSlider slider) const { return heldSlider == slider; }
    void letGoOfSlider(HeldSlider);
    /// These show the column that changed. A step that touches no note or only velocities lets an open chord go on, any
    /// other ends it.
    /// While isRecording(), Undo takes back all that was recorded, if there is anything, and turns recording off.
    void undo();
    void redo();

    // Playing
    /// Whether the song plays, or will as soon as the engine gets to it.
    bool isPlaying() const { return playing; }
    /// Whether the ears have got to the last Play. Until then, what is heard tells nothing about it.
    bool isPlayHeard() const;
    void togglePlay();
    /// To step 1 of the song. While playing, the step that plays now ends first, and notes sound on. While it plays
    /// backwards, to the end of the song or of what Loop repeats.
    void backToStart();
    bool isLooping() const { return looping; }
    void setLooping(bool);
    /// Whether a click is heard on every fourth step while the song plays. Off at first, also in the next run of the
    /// app. It is no part of the song.
    bool isMetronomeOn() const { return metronomeOn; }
    void setMetronomeOn(bool);
    /// Whether everything that follows the tempo goes at exactly half of it, to record a hard part slowly. Off at
    /// first, also in the next run of the app. It is no part of the song.
    bool isAtHalfSpeed() const { return halfSpeed; }
    void setHalfSpeed(bool);
    /// Off at first, also in the next run of the app. It is no part of the song.
    Reverse reverse() const { return reverseNow; }
    void setReverse(Reverse);
    /// Whether the playhead goes from right to left.
    bool isReversed() const { return reverseNow != Reverse::off; }
    PlayDirection direction() const { return isReversed() ? PlayDirection::backwards : PlayDirection::forwards; }
    /// Whether Reverse::sound may come next, so that it is ready by then.
    void prepareSoundBackwards(bool isLikely);
    /// What Loop repeats: the group or the place on screen. A right click copy leaves the loop in place during playback.
    std::optional<PlaceRange> loopedPlaces() const;
    bool keepsPlayingSectionInView() const { return loopBeforeCopy.has_value(); }
    /// What is being done with a copy by right click, while the listeners hear of it.
    CopyStep copyStep() const { return stepNow; }
    /// Undo or Redo has changed the song, and historyLedHere() has not come yet.
    bool isInHistory() const { return isHistoryShown; }
    /// Where to draw the playhead: the step that is heard now, or where it waits while stopped.
    /// Draw it only when isPlayheadShown(). The place is empty while it is not in the song.
    PlayPosition playhead() const;
    /// Whether the playhead lies in the column on screen.
    bool isPlayheadShown() const;
    /// Whether the cursor goes along its row with the playhead, as it does while recording. It only passes the notes
    /// there, and nobody has chosen them. So the tools for selected slots have to wait.
    bool cursorFollows() const { return playing && recordOn && isPlayheadShown(); }

    /// Shows the person a short message, such as why something did not happen.
    void say(const juce::String&);
    /// Ends this message early. Does nothing when another one is there by now.
    void takeBack(const juce::String&);

    class Listener {
    public:
        virtual ~Listener() = default;
        /// After openSong() and swapSong(). What a hand holds and what is half typed was meant for the song before, so
        /// it ends, and nothing of it goes into this one.
        virtual void letGoOfSong() {}
        virtual void otherSongInView() {}   ///< After swapSong(). The ones below tell what else is different then.
        virtual void shownPlaceChanged() {} ///< Another column is on screen.
        /// Undo or Redo led to the column on screen, maybe the same as before. True when it is the same and this step
        /// has given it other patterns, but not because of a note.
        virtual void historyLedHere(bool /*hasArranged*/) {}
        virtual void selectionChanged() {}    ///< The cursor or the selection.
        virtual void erased() {}              ///< From now on, redness() is above 0 for a moment.
        virtual void playheadMoved() {}       ///< At most once for each screen refresh, and when it is placed by hand.
        /// Automation has moved a control that is in view, or Stop has brought back what the song has. At most once for
        /// each screen refresh. See songOnControls().
        virtual void heardControlsMoved() {}
        virtual void modeChanged() {} ///< Any other value above, such as playing, looping, the selected row or velocity.
        virtual void letGoOfKeys() {} ///< After Stop, and for another song. Not when the song ends by itself.
        /// A key that pressKey() has taken is one too many after all. It never sounded, and nothing is held any more.
        virtual void keyStaysSilent(Press) {}
        virtual void messageToShow(const juce::String&) {}     ///< Why something did not happen, in plain English.
        virtual void messageToTakeBack(const juce::String&) {} ///< Only if it is still there.
        /// Whether it shows something that belongs to the current instrument, such as the sounds to choose from for it.
        /// While it does, tapSlot() leaves the instrument.
        virtual bool keepsInstrument() const { return false; }
    };
    void addListener(Listener* listener) { listeners.add(listener); }
    void removeListener(Listener* listener) { listeners.remove(listener); }

private:
    /// The pitch that a note has reached in a drag, in a pattern that was on screen.
    struct TriedPitch {
        Identity pattern;
        SlotPosition slot;
        Pitch pitch;
        std::optional<Note> insteadOfStop; // Only when the slot holds a stop, which becomes this note.
    };

    /// The part of the selection that a copy of it brings onto the grid, and the slots that it takes there.
    struct Landing {
        SlotRect from;
        CellSelection to;
    };

    struct HalfDoneHere {
        HalfDone what;
        ShownPatterns patterns;
    };

    /// Whose edits the open undo group collects. There is none while it is nobody.
    enum class StepOf { nobody, chord, slider, carry, take };

    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void beginHalfDone(HalfDone);
    bool forgetHalfDone();
    static Note* noteToTry(Song&, const TriedPitch&);
    void playTriedChange();
    void forgetTriedChange();
    void followSong() { followSong(group()); }
    void followSong(std::optional<PlaceRange> groupNow);
    enum class MoveBy { hand, playback };
    void showPlace(int place, std::optional<Identity> heldLoop, MoveBy = MoveBy::hand);
    void showPlaceKeepingFollow(int place);
    void rememberGroup();
    std::optional<PlaceRange> groupInHistory() const;
    void replaceGroup(std::optional<PlaceRange>);
    void followPlayback();
    void followSongInBackground();
    void followTo(const Playhead&);
    void goTo(int place, std::optional<int> row);
    enum class OrderSelection { browse, placement };
    void select(int place, std::optional<int> row, OrderSelection, bool isGroupChosen,
                std::optional<Identity> heldLoop = std::nullopt);
    void selectCopy(OrderSlot);
    void holdScreen(bool isHeld, bool atCopy);
    void selectAndHold(int place, std::optional<int> row);
    void selectToGoThere(int place, std::optional<int> row);
    void goWhereWheelRests();
    void goWhereWheelIs();
    PlaceRange nextWhileWheelTurns() const;
    bool isInGroup(int place) const;
    bool endPreviewsAndPlay(const PlayPosition&);
    bool watchesPlayback() const;
    PlayOptions playOptions() const;
    bool sendPlayOptions();
    PlayPosition shownPosition() const { return {shownPlace(), 0}; }
    bool changeDuringChord(const Command&, HeldSlider);
    bool edit(const Command&);
    void collectStepOf(StepOf);
    void endSteps();
    void endWhatHandsDo();
    void comeBack(bool stillPlays);
    bool goesOnInBackground() const;
    void endTakeAtOnce();
    bool isWritingKeys() const
    {
        return writing && !showsBack() && !isDragging() && !isCarrying() && !wantsToRecord();
    }
    bool wantsToRecord() const { return playing && recordOn && writing && !showsBack(); }
    void tellWhyNothingIsRecorded();
    bool isRecordingKeys() const { return isRecording() && !isDragging() && !isCarrying(); }
    bool showsBack() const { return sideInView == PatternSide::automation; }
    Press pressToWrite(const WaitingKeys::Key&, Press slidFrom);
    bool pressToHear(const WaitingKeys::Key&, Press slidFrom);
    std::optional<int> trackWhileWaiting(Pitch) const;
    void sound(const WaitingKeys::Key&, int track);
    Note asPlayedOn(int track, Note) const;
    Note soundingArp(const ArpKeys&) const;
    void decideArp(const Note& ofFirstKey);
    void soundInArp(const WaitingKeys::Key&, Press slidFrom, bool beginsChord);
    void soundWaitingInArp(const WaitingKeys::Key&);
    void settleArp(const WaitingKeys::Answer&);
    void joinArp(const WaitingKeys::Keys&);
    void recordInArp(const WaitingKeys::Key&);
    std::optional<std::uint32_t> visitOf(Press) const;
    void tellHeldArp();
    bool needsMoreFingersThanAreDown(Pitch) const;
    void settle(const WaitingKeys::Answer&);
    void settleUntil(WaitingKeys::Time);
    void giveFreeTracks();
    void refuseSilent(WaitingKeys::Keys&);
    void join(const WaitingKeys::Key&);
    void joinAll(const WaitingKeys::Keys&);
    void refuse(const WaitingKeys::Key&);
    void endChord();
    void settleWaitingKeys();
    void closeChord();
    void finishChord();
    void beginNextChord(const WaitingKeys::Keys&);
    void beginOrEndTake();
    void beginTake();
    void endTake();
    void tellTakeOfSteps();
    void silenceWhatIsWiped();
    void goOnWiping();
    std::optional<int> trackForPad(PadNumber);
    void recordPad(const WaitingKeys::Key&, int track, WaitingKeys::Time);
    Press pressToRecord(const Note&, Press slidFrom, LiveEngine::Clock::time_point when);
    bool waitsInRecording(const WaitingKeys::Key&, LiveEngine::Clock::time_point when, bool areOthersHeld);
    void pressToRecordInArp(const WaitingKeys::Key&, Press slidFrom, bool waits, bool areOthersHeld);
    void writeRecorded(const WaitingKeys::Keys&);
    void writeRecorded(const WaitingKeys::Key&, int track);
    RecordedStart startAt(LiveEngine::Clock::time_point when, bool together) const;
    std::uint32_t visitAt(LiveEngine::Clock::time_point when) const;
    void letGoInRecording(Press, LiveEngine::Clock::time_point when);
    void placeRecorded(WaitingKeys::Time);
    void writeStops();
    void endArpNote(const std::vector<RecordedKeys::Key>& ended);
    void letGoOfAllRecorded(LiveEngine::Clock::time_point when);
    void step(int steps);
    SlotPosition moveBySteps(int steps);
    void placeCursor(SlotPosition, const SlotRect& newSelection);
    void placeSelection(SlotPosition, const CellSelection&);
    void forgetPlaceOfCopy();
    /// The same when it was not the person who moved it. See paste().
    void carryCursorTo(SlotPosition, const SlotRect& newSelection, MoveBy = MoveBy::hand, const CellSelection* = nullptr);
    void selectWritten(const SlotRect&);
    void moveCursorOn(const SlotRect& written);
    void moveCursorBy(int steps);
    struct Erasure {
        LiveEngine::Clock::time_point when;
        std::shared_ptr<const Song> song; // As the erasure left it, so that any other change shows.
        ShownPatterns patterns;
        Selected selected;
    };

    /// What Shift and the arrow keys move.
    struct Carried {
        std::shared_ptr<const Song> start;
        Selected before;
        SlotRect source;
        int place;
        SlotDistance distance{};
        std::shared_ptr<const Song> now; // As the last arrow left it, so that any other change shows.
    };

    /// The song on the controls and what their note changes in it. They are made anew after each edit.
    struct SettingsWithNote {
        std::shared_ptr<const Song> from, shown;
        std::optional<AutomationNoteAt> note;
        ControlChanges changes;
    };
    PlayPosition automationPosition() const;
    std::optional<AutomationNoteAt> automationAt(PlayPosition) const;
    const AutomationNote* find(const AutomationNoteAt&) const;
    std::optional<AutomationNoteAt> selectedAutomationNote() const;
    const SettingsWithNote& settingsWithNote() const;
    void controlsChanged();
    void armingChanged();
    bool followNote();
    bool openInstrumentInNote();
    void takeInstrumentOfFront();
    void goToInstrumentOfNote();
    void sendSong();
    bool hearsArmedNote() const { return !playing && armedSlot().has_value(); }

    void turnOver(PatternSide);
    const SideCommands& commands() const { return commandsOn(sideInView); }
    SideBlock copyFrom(const SlotRect& slots) const
    {
        return copyOf(sideInView, editor.song(), shownColumn(), slots);
    }
    /// What copy() holds of one side.
    struct Copied {
        SideBlock block;
        /// Its top left. Empty once the person has moved the cursor or the selection, or has pasted it.
        std::optional<SlotPosition> from;
        bool wholePattern = false;
        bool wasOtherSongInView = false; ///< Since then.
    };
    const std::optional<Copied>& copied() const { return clipboards.at(static_cast<std::size_t>(sideInView)); }
    Selected selectedNow() const { return {cursorPosition, cells}; }
    bool pickUpSelection();
    bool isCarriedHere() const;
    bool carryTo(SlotDistance);
    void tellErased();
    void rememberSelection(const MovedSelection::Side& before);
    void crossMovedSelection(const Song& left, std::size_t step, bool isUndo);
    void selectSourceOrCopy(std::size_t step);
    CopyStep copyStepOf(const std::optional<HistoryStep>&) const;
    void placeCopy(const Landing&);
    std::optional<Landing> landingOfCopyAt(SlotPosition topLeft) const;
    SlotPosition besideSelection(SlotDistance direction) const;
    Gaps pasteGaps() const;
    bool pasteAt(SlotPosition topLeft, const SideBlock&);
    std::optional<Note> firstSelectedNote() const;
    SlotRect slotsOfNoteSliders() const;
    void undoWhatSliderDid(HeldSlider);
    /// A note at the cursor, and where that is.
    struct NoteInSong {
        int song; // See timesSongChanged.
        Identity pattern;
        SlotPosition slot;
        Velocity velocity;
        bool operator==(const NoteInSong&) const = default;
    };
    /// Lives as long as an action that does several things, such as Paste, which writes and then moves the cursor on.
    /// Velocity follows only the note where all of that ends, and none at all while somebody types or records.
    class WholeAction {
    public:
        enum class Kind { other, typing };
        explicit WholeAction(Workspace& w, Kind k = Kind::other) : workspace(w), kind(k)
        {
            ++workspace.actionsUnderWay;
        }
        ~WholeAction();

    private:
        Workspace& workspace;
        Kind kind;
        JUCE_DECLARE_NON_COPYABLE(WholeAction)
    };
    bool followVelocity();
    std::optional<NoteInSong> noteForVelocity() const;
    void showVelocityOfNoteAtCursor();
    void showVelocityOf(const std::optional<Note>&);
    int selectedNotes() const;
    bool isInstrumentKept();
    void switchToInstrumentAt(SlotPosition);
    std::optional<InstrumentNumber> instrumentAt(SlotPosition) const;
    void undoOrRedo(bool isUndo);
    std::optional<HistoryStep> goThroughHistory(const std::function<std::optional<HistoryStep>()>& step);
    void movePlayheadTo(int step);
    PlayPosition whereToStartAgain() const;
    void startPlaying();
    /// False when the engine refuses, and the song plays on. The other song ends too when it is about to take over from
    /// this one, unless it is told to go on.
    bool stopPlaying(bool otherGoesOn = false);
    bool jump(std::optional<int> place, const std::function<bool()>& askEngine);
    void rememberGoal(std::optional<int> place);
    void tellOfRefusal();
    void waitAt(const PlayPosition&);
    Press holdNotes(const SlotRect&);
    Press holdNote(int track, const Note&);
    Layer layerBesideSong() const;
    bool isHeardInSong(InstrumentNumber) const;
    std::optional<Note> noteAt(SlotPosition) const;
    void goToTrackOf(InstrumentNumber);
    bool followTrackOfCursor();
    void playNextKeyWith(InstrumentNumber);
    bool hasSoundFor(const Note&);
    void lookForNeededSound();
    void sayNothingToPlay();
    void sayEngineIsBehind();
    void tellModeChanged();

    Editor& editor;
    LiveEngine& engine;
    HeardPlayhead& heard;
    juce::ChangeBroadcaster& heardChanges;
    juce::ChangeBroadcaster& songChanges;
    std::optional<PadNumber> padTarget;
    const Toggles& toggles;

    int latestChoice = 0;             // See choice. No two songs share a number.
    std::optional<Identity> turnedTo; // By the wheel, while playback has not followed there. See turnTo().
    juce::uint32 lastTurn = 0;
    juce::TimedCallback wheelRests{[this] { goWhereWheelRests(); }};
    int timesArmed = 0; // Counts the ends, too.
    int timesSongChanged = 0;
    int timesInHistory = 0;
    int actionsUnderWay = 0;                // See WholeAction.
    std::optional<NoteInSong> velocityFrom; // Was at the cursor when Velocity last looked. See followVelocity().
    std::optional<AutomationNoteAt> toldNote; // Was on the controls when their listeners last heard of it.
    mutable SettingsWithNote shownSettings;
    HeardControls heardControls;
    SlotPosition cursorPosition;
    CellSelection cells;
    SlotRect selectedSlots;
    std::optional<Erasure> lastErasure;
    std::optional<Carried> carried;
    CopyStep stepNow = CopyStep::none; // See copyStep().
    bool isHistoryShown = false; // See isInHistory().
    bool wrapPaste = false;
    std::array<std::optional<Copied>, 2> clipboards; // One for each side.
    DragAction chosenDragAction = DragAction::move;
    bool writing = true;
    bool recordOn = false;
    RecSnap snap = RecSnap::one;

    bool metronomeOn = false;
    bool halfSpeed = false;
    Reverse reverseNow = Reverse::off;
    bool isRecordingHeldBack = false; // By Reverse, and somebody has been told so.
    PlaybackOfSong background; // Of the song that is not in view. The engine has one there, also when we do not.
    std::optional<Identity> followedInHistory; // Plays on while Undo and Redo keep showing it.
    bool gridIsHeld = false;
    HeldSlider draggedGraph = nullptr;
    bool gridIsCovered = false;
    std::optional<HalfDoneHere> halfDone;

    HeldNotes held;
    ChordTracks heldKeys;
    std::optional<WrittenChord> chord;
    WaitingKeys waitingKeys; // What they are is not known yet, so nothing of them is written.
    bool keysAreArp = false; // The keys that are down now. Or else each has a track of its own.
    ArpKeys arpKeys;         // Those that belong together.
    ArpKeys waitingArpKeys;  // Those of waitingKeys. While there are any, only these are heard.
    int arpTrack = 0;
    std::optional<Note> toldArpNote;
    struct LiveArp {
        Identity sound;
        std::array<double, ArpPitches::count - 1> settings;
        std::optional<ArpPitches> chord;
    };
    std::optional<LiveArp> liveArp;
    std::optional<InstrumentNumber> needsSound; // The last message to choose one was about this instrument.
    juce::TimedCallback settleSoon{[this] { settleWaitingKeys(); }};
    WaitingKeys::Time lastLook;
    Press chosenPresetPress = Press::none;
    Press slotPress = Press::none;
    // What the drag on the grid will do to the song, or nothing without one. The engine then has a song of its own. It
    // returns false once the drag changes nothing any more.
    std::function<bool(Song&)> triedChange;
    // The open sound as a selected automation note has it, for the preview of a wave. Only the engine gets it, as one
    // more instrument, so all else sounds as the song has it.
    std::optional<Instrument> soundInNote;
    Press stepPress = Press::none;
    const Press beatPreviews = held.newPress(); // Shared by all notes that end by themselves.
    HeldSlider heldSlider = nullptr;
    std::vector<NewSlot> arpBeforeDrag;
    std::map<std::string, PlayPosition> sweepStarts; // One drag can move several controls.
    StepOf openStep = StepOf::nobody;

    std::optional<Take> take; // While there is one, all edits belong to its step.
    juce::TimedCallback hearStepsSoon{[this] { hearSteps(); }};
    RecordedKeys recorded;
    Take::Silence silenced; // What the engine was told last.

    // What the listeners were told last.
    bool toldPlaying = false, toldBackground = false;
    PlayPosition toldPlayhead;

    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Workspace)
};

} // namespace iconsequence
