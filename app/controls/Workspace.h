#pragma once

#include "../grid/HeardPlayhead.h"
#include "../options/Toggles.h"
#include "HeardPlace.h"
#include "HeldNotes.h"
#include "PlaceGroup.h"
#include "core/edit/Editor.h"
#include "core/edit/Selection.h"
#include "core/edit/SlotCommands.h"
#include "synth/engine/LiveEngine.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace iconsequence {

/// What happens to the original when notes are dragged to another place.
enum class DragAction { move, copy };

/// A slider that is being dragged, or the grid while the wheel turns over a note. Null for any other edit.
using HeldSlider = const juce::Component*;

/// What the grid, the note tools and the piano keys share, and that is not part of the song: where the
/// cursor is, what is selected, which pattern is shown, and how the next note will be written.
///
/// It draws nothing and holds no editing rules. Each action asks the core to change the song, then puts
/// the cursor and the selection where they belong. Use it from the screen's thread only.
///
/// Its listeners do not hear about changes to the song itself. AppContext::songChanges tells those.
///
/// Playback starts, stops and jumps only through here, never straight through the engine, because this knows
/// which command it is waiting to hear. When the engine has no room for one, playback goes on as it was, and a
/// message says so.
class Workspace final : private juce::ChangeListener {
public:
    Workspace(Editor&, LiveEngine&, const HeardPlayhead&, juce::ChangeBroadcaster& heardChangesToFollow,
              juce::ChangeBroadcaster& songChangesToFollow, const Toggles&);
    ~Workspace() override;

    // The pattern on screen. Always one that is in the song, also right after an edit.
    PatternId shownPatternId() const { return shownNow().pattern; }
    const Pattern& shownPattern() const;
    /// The place in the song's order that is shown. Empty for a pattern shown on its own.
    std::optional<int> shownOrderIndex() const { return shownNow().orderIndex; }
    /// Does nothing when the song has no such pattern. The cursor keeps its place.
    void showPattern(PatternId, std::optional<int> orderIndex);

    // Places in the song's order, counted from 0.
    /// For a tap on a place: shows its pattern. While the song plays, playback goes there when the step that
    /// plays now ends, and keeps its place in the pattern. Ends the group, unless the place lies in it.
    void goToPlace(int place);
    /// The selected places. Through every edit of the order they stay the same positions.
    std::optional<PlaceRange> group() const;
    /// Empty to select none.
    void setGroup(std::optional<PlaceRange>);

    /// Opens another song and starts afresh: first pattern, cursor at the top left, stopped.
    /// Lets go of every note that is held. On an Error the open song stays as it was, and so do playback and the held
    /// notes. That also happens when the engine refuses to stop.
    Status openSong(Song);

    // Cursor and selection. The cursor always lies inside the selection.
    SlotPosition cursor() const { return cursorPosition; }
    const SlotRect& selection() const { return selectedSlots; }

    /// A press on a slot. If that toggle is on, sounds its note until letGoOfNotes(), and changes nothing else.
    /// While the song plays, this and whatever else the grid lets hear sounds beside it, on the note's own track.
    void hearSlot(SlotPosition);
    /// The same whatever the toggle says. For the wheel, which has just changed the pitch of this note.
    void soundSlot(SlotPosition);
    /// For a drag that will change the pitch of this note: sounds it at the new pitch, until letGoOfNotes(). Until
    /// setDragging(false), the song also plays it at that pitch, through any edit. The open song stays as it is.
    void tryPitch(SlotPosition, Pitch);
    /// Ends what hearSlot(), soundSlot() or tryPitch() sounds. For a press that turns into a drag, and for the wheel.
    void letGoOfNotes();
    /// Sounds the note in this slot for a beat, for a preview. Slots without a note stay silent.
    void soundSlotForABeat(SlotPosition);
    /// The press ended on the same slot, so it was a tap: puts the cursor there, selects it alone, moves the
    /// velocity slider to a tapped note's loudness, and moves the playhead if that toggle is on. Silent.
    void tapSlot(SlotPosition);
    /// Selects a rectangle, such as SlotRect::spanning() while dragging. The cursor goes to its top left.
    void select(const SlotRect&);
    void selectTrack(); ///< The cursor's whole track. The cursor stays.
    void selectAll();   ///< The whole pattern. The cursor stays.
    /// If that toggle is on, the notes in the new step sound for a beat, but only while stopped.
    void stepBack() { step(-1); }
    void stepForward() { step(1); }
    /// The same for a button that can be held down: the notes sound until letGo().
    Press pressStep(int steps);

    /// A piano key goes down: sounds nextNote() on the cursor's track until letGo(), and writes it while writing
    /// is on, but never during a drag on the grid.
    Press pressKey(Pitch);
    /// Sounds a note on the cursor's track until letGo(), and writes nothing. For trying out a sound.
    Press pressNote(const Note&);
    /// Ends the notes of one press, except on tracks where a later press sounds by now.
    void letGo(Press press) { held.letGo(press); }

    /// Call with true when a finger or the mouse comes down on the grid, and with false when it lets go, after
    /// tapSlot() or dropSelection(). In between, playback does not switch the pattern on screen. It catches up
    /// afterwards. Letting go also ends the sound of hearSlot(), and what tryPitch() does.
    void setDragging(bool);
    /// Buttons outside the grid that edit, or change the selection, do nothing while this is true.
    bool isDragging() const { return dragging; }

    /// What the Move/Copy button is set to. Move at first.
    DragAction dragAction() const { return chosenDragAction; }
    void setDragAction(DragAction);
    /// Drops the selection, or a copy of it, this far away or as far as the grid allows. The selection goes
    /// with it, and the cursor to its top left. While dragging, show it at limitToGrid(selection(), distance).
    /// Call this once, at the end. Pass dragAction() as it was when the drag began, or copy when a modifier key
    /// asks for that.
    void dropSelection(SlotDistance, DragAction);

    // Notes at the cursor
    /// Whether playing the piano keys also writes notes. On at first.
    bool isWriting() const { return writing; }
    void setWriting(bool);
    /// What a key writes and sounds now: this pitch with the current instrument and velocity.
    Note nextNote(Pitch) const;
    /// Writes nextNote() at the cursor, whether or not writing is on.
    void enterNote(Pitch);
    void enterStop();
    void enterBreak();
    std::optional<Note> noteAtCursor() const;
    /// For the next note, and what the slider shows.
    Velocity velocity() const { return nextVelocity; }
    /// Also changes the note at the cursor, or every selected note when that toggle is on.
    /// See change() about the slider.
    void setVelocity(Velocity, HeldSlider = nullptr);
    void setGlideAtCursor(bool);
    /// The current instrument, which new notes get.
    InstrumentNumber instrument() const { return currentInstrument; }
    void setInstrument(InstrumentNumber); ///< Silent.
    /// Lets a sound be heard that was just chosen: this note, on the cursor's track, for half a second. Silent
    /// while the song plays, and while something is held on that track, so that a choice never disturbs either.
    void hearChosenSound(const Note&);

    // The selected slots
    bool isNoteSelected() const; ///< Whether at least one of them holds a note.
    void clear();
    void cut();
    void copy();
    bool canPaste() const { return clipboard.has_value(); }
    void paste(); ///< At the cursor, which then moves right by the width of the block.
    /// Places a copy of the selected slots with its top left here, by the rules of paste(). What copy() holds, the
    /// cursor and the selection stay as they are.
    void copySelectionTo(SlotPosition topLeft);
    void transpose(int semitones);
    void rotate(int steps);      ///< Right when positive.
    void setInstrumentOfNotes(); ///< Gives every selected note the current instrument.

    // Changing the song
    /// Makes one edit, or tells the listeners why it cannot be made. Every edit that can happen while a slider
    /// is held must go through here. Each is an undo step of its own, except that what one slider changes while
    /// it is held is one step, up to an edit from anywhere else.
    bool change(const Command&, HeldSlider = nullptr);
    void letGoOfSlider(HeldSlider);
    /// These show the pattern that changed.
    void undo();
    void redo();

    // Playing
    /// Whether the song plays, or will as soon as the engine gets to it.
    bool isPlaying() const { return playing; }
    /// Whether the ears have got to the last Play. Until then, what is heard tells nothing about it.
    bool isPlayHeard() const;
    void togglePlay();
    /// To step 1 of the song. While playing, the step that plays now ends first, and notes sound on.
    void backToStart();
    bool isLooping() const { return looping; }
    void setLooping(bool);
    /// What Loop repeats: the group, or else the place on screen. Empty while Loop is off.
    std::optional<PlaceRange> loopedPlaces() const;
    /// Where to draw the playhead: the step that is heard now, or where it waits while stopped.
    /// Draw it only when isPlayheadShown().
    PlayPosition playhead() const;
    /// Whether the playhead lies in the pattern on screen, at the same place in the order.
    bool isPlayheadShown() const;

    /// Shows the person a short message, such as why something did not happen.
    void say(const juce::String&);
    /// Ends this message early. Does nothing when another one is there by now.
    void takeBack(const juce::String&);

    class Listener {
    public:
        virtual ~Listener() = default;
        virtual void shownPatternChanged() {} ///< Another pattern is on screen.
        virtual void selectionChanged() {}    ///< The cursor or the selection.
        virtual void playheadMoved() {}       ///< At most once for each screen refresh, and when it is placed by hand.
        virtual void modeChanged() {} ///< Any other value above, such as playing, looping, drag action or velocity.
        virtual void messageToShow(const juce::String&) {}     ///< Why something did not happen, in plain English.
        virtual void messageToTakeBack(const juce::String&) {} ///< Only if it is still there.
    };
    void addListener(Listener* listener) { listeners.add(listener); }
    void removeListener(Listener* listener) { listeners.remove(listener); }

private:
    /// The pitch that a drag has reached, in the pattern that was on screen.
    struct TriedPitch {
        Identity pattern;
        SlotPosition slot;
        Pitch pitch;
    };

    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void playTriedPitch();
    void forgetTriedPitch();
    void followSong();
    void followPlayback();
    void followTo(const Playhead&);
    bool endPreviewsAndPlay(const PlayPosition&);
    bool watchesPlayback() const;
    PlayOptions playOptions() const;
    bool sendPlayOptions();
    PlayPosition shownNow() const;
    void groupEditsOf(HeldSlider);
    void step(int steps);
    void placeCursor(SlotPosition, const SlotRect& newSelection);
    void moveCursorAfterEntry();
    void moveCursorBy(int steps);
    void shiftSelection(SlotDistance);
    bool pasteAt(SlotPosition topLeft, const SlotBlock&);
    void showVelocityOfNoteAtCursor();
    void goThroughHistory(const std::function<std::optional<HistoryStep>()>& step);
    void movePlayheadTo(int step);
    void startPlaying();
    bool stopPlaying(); ///< False when the engine refuses, and the song plays on.
    bool jump(std::optional<int> place, const std::function<bool()>& askEngine);
    void rememberGoal(std::optional<int> place);
    void tellOfRefusal();
    void waitAt(const PlayPosition&);
    Press holdNotes(const SlotRect&);
    Layer layerOfGrid() const;
    const Note* noteAt(SlotPosition) const;
    void sayNothingToPlay();
    void sayEngineIsBehind();
    void tellModeChanged();

    Editor& editor;
    LiveEngine& engine;
    const HeardPlayhead& heard;
    juce::ChangeBroadcaster& heardChanges;
    juce::ChangeBroadcaster& songChanges;
    const Toggles& toggles;

    PlayPosition shown; // Always step 0. An edit can take it out of the song, so read shownNow().
    SlotPosition cursorPosition;
    SlotRect selectedSlots;
    std::optional<SlotBlock> clipboard;
    Velocity nextVelocity{Velocity::highest};
    InstrumentNumber currentInstrument{1};
    DragAction chosenDragAction = DragAction::move;
    bool writing = true;

    std::optional<PlaceRange> selectedGroup; // Counts in knownOrder. An edit can move it, so read group().
    std::vector<SongPlace> knownOrder;

    bool looping = false;
    std::optional<PlayOptions> engineOptions = PlayOptions{}; // Empty when we cannot know them.
    /// From the moment the engine accepts Play until it accepts Stop, or runs out of steps to play.
    bool playing = false;
    /// Where the playhead is while nothing plays, and its place in the order, also while an edit has taken that out.
    PlayPosition waitingPlayhead;
    std::optional<Identity> waitingPlace;
    std::uint64_t playCommand = 0;  // The last Play. What is heard from before it is out of date.
    std::uint64_t jumpCommand = 0;  // The last jump. What is heard from before it does not change the screen.
    std::optional<Identity> goal;   // The place in the order that the last Play or jump went for.
    HeardPlace followed;            // What was heard last, since Play.
    bool hasEnteredPattern = false; // Playback has, and it is not on screen yet because of a drag.
    bool dragging = false;

    HeldNotes held;
    Press slotPress = Press::none;
    std::optional<TriedPitch> triedPitch; // While there is one, the engine has a song of its own.
    Press stepPress = Press::none;
    const Press beatPreviews = held.newPress(); // Shared by all notes that end by themselves.
    HeldSlider groupedSlider = nullptr;         // Whose undo group is open.

    // What the listeners were told last.
    bool toldPlaying = false;
    PlayPosition toldPlayhead;

    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Workspace)
};

} // namespace iconsequence
