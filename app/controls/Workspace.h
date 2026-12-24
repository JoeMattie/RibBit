#pragma once

#include "../grid/HeardPlayhead.h"
#include "../options/Toggles.h"
#include "HeldNotes.h"
#include "LiveRecorder.h"
#include "core/edit/Editor.h"
#include "core/edit/Selection.h"
#include "core/edit/SlotCommands.h"
#include "synth/engine/LiveEngine.h"

#include <optional>

namespace iconsequence {

/// What happens to the original when notes are dragged to another place.
enum class DragAction { move, copy };

/// A slider that is being dragged, or null for any other edit.
using HeldSlider = const juce::Component*;

/// What the grid, the note tools and the piano keys share, and that is not part of the song: where the
/// cursor is, what is selected, which pattern is shown, and how the next note will be written.
///
/// It draws nothing and holds no editing rules. Each action asks the core to change the song, then puts
/// the cursor and the selection where they belong. Use it from the screen's thread only.
///
/// Its listeners do not hear about changes to the song itself. AppContext::songChanges tells those.
///
/// Playback starts, stops and jumps only through here, never straight through the engine, because this
/// remembers what was asked for while the engine has yet to do it.
class Workspace final : private juce::ChangeListener, private Toggles::Listener {
public:
    using Moment = HeldNotes::Moment;

    Workspace(Editor&, LiveEngine&, const HeardPlayhead&, juce::ChangeBroadcaster& heardChangesToFollow,
              juce::ChangeBroadcaster& songChangesToFollow, Toggles&);
    ~Workspace() override;

    // The pattern on screen. Always one that is in the song, also right after an edit.
    PatternId shownPatternId() const { return shownNow().pattern; }
    const Pattern& shownPattern() const;
    /// The place in the song's order that is shown. Empty for a pattern shown on its own.
    std::optional<int> shownOrderIndex() const { return shownNow().orderIndex; }
    /// Does nothing when the song has no such pattern. The cursor keeps its place.
    void showPattern(PatternId, std::optional<int> orderIndex);

    /// Opens another song and starts afresh: first pattern, cursor at the top left, stopped.
    /// On an Error the open song stays as it was, and so does playback. That also happens when the engine
    /// refuses to stop.
    Status openSong(Song);

    // Cursor and selection. The cursor always lies inside the selection.
    SlotPosition cursor() const { return cursorPosition; }
    const SlotRect& selection() const { return selectedSlots; }

    /// A press on a slot. If that toggle is on, sounds its note until letGoOfNotes(), and changes nothing else.
    void hearSlot(SlotPosition);
    /// Ends what hearSlot() sounds. For a press that turns into a drag.
    void letGoOfNotes();
    /// The press ended on the same slot, so it was a tap: puts the cursor there, selects it alone, moves the
    /// velocity slider to a tapped note's loudness, and moves the playhead if that toggle is on. Silent.
    void tapSlot(SlotPosition);
    /// Selects a rectangle, such as SlotRect::spanning() while dragging. The cursor goes to its top left.
    void select(const SlotRect&);
    void selectTrack(); ///< The cursor's whole track. The cursor stays.
    void selectAll();   ///< The whole pattern. The cursor stays.
    /// If that toggle is on, the notes in the new step sound for a beat.
    void stepBack() { step(-1); }
    void stepForward() { step(1); }
    /// The same for a button that can be held down: the notes sound until letGo().
    Press pressStep(int steps);

    /// A piano key goes down: sounds nextNote() on the cursor's track until letGo(). While writing is on, it also
    /// writes the note at the cursor, but never during a drag on the grid. While recording, the note goes in at
    /// the playhead instead, on the step that was nearest to the moment of the touch.
    Press pressKey(Pitch, Moment when = LiveEngine::Clock::now());
    /// Sounds a note on the cursor's track until letGo(), and writes nothing. For trying out a sound.
    Press pressNote(const Note&);
    /// Ends the notes of one press, except on tracks where a later press sounds by now.
    void letGo(Press press, Moment when = LiveEngine::Clock::now()) { held.letGo(press, when); }

    /// Call with true when a finger or the mouse comes down on the grid, and with false when it lets go, after
    /// tapSlot() or dropSelection(). In between, playback does not switch the pattern on screen. It catches up
    /// afterwards. Letting go also ends the sound of hearSlot().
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
    /// Also changes the note at the cursor, or every selected note when that toggle is on. Not while recording,
    /// because the cursor then runs over notes that nobody chose. See change() about the slider.
    void setVelocity(Velocity, HeldSlider = nullptr);
    void setGlideAtCursor(bool);
    /// The current instrument, which new notes get.
    InstrumentNumber instrument() const { return currentInstrument; }
    void setInstrument(InstrumentNumber);

    // The selected slots
    void clear();
    void cut();
    void copy();
    bool canPaste() const { return clipboard.has_value(); }
    void paste(); ///< At the cursor, which then moves right by the width of the block.
    void transpose(int semitones);
    void rotate(int steps); ///< Right when positive.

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
    void togglePlay();
    /// To step 1 of the song. While playing, the step that plays now ends first, and notes sound on.
    void backToStart();
    bool isLooping() const { return playOptions.loopPattern; }
    void setLooping(bool);

    // Live recording
    /// The round record button. Stays as it is when the song stops.
    bool isRecordOn() const { return recordOn; }
    void setRecordOn(bool);
    /// Whether what is played on the keys goes in at the playhead: the song plays, and both the record button and
    /// writing are on. The cursor then follows the playhead along its track.
    bool isRecording() const { return playing && recordOn && writing; }

    /// Where to draw the playhead: the step that is heard now, or where it waits while stopped.
    /// Draw it only when isPlayheadShown().
    PlayPosition playhead() const;
    /// Whether the playhead lies in the pattern on screen, at the same place in the order.
    bool isPlayheadShown() const;

    /// Shows the person a short message, such as why something did not happen.
    void say(const juce::String&);

    class Listener {
    public:
        virtual ~Listener() = default;
        virtual void shownPatternChanged() {} ///< Another pattern is on screen.
        virtual void selectionChanged() {}    ///< The cursor or the selection.
        virtual void playheadMoved() {}       ///< At most once for each screen refresh, and when it is placed by hand.
        virtual void modeChanged() {} ///< Any other value above, such as playing, looping, drag action or velocity.
        virtual void messageToShow(const juce::String&) {} ///< Why something did not happen, in plain English.
    };
    void addListener(Listener* listener) { listeners.add(listener); }
    void removeListener(Listener* listener) { listeners.remove(listener); }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void togglesChanged() override;
    void followSong();
    void followPlayback();
    void followRecording();
    void showWhatPlays();
    PlayPosition shownNow() const;
    void groupEditsOf(HeldSlider);
    void step(int steps);
    void placeCursor(SlotPosition, const SlotRect& newSelection);
    void moveCursorAfterEntry();
    void moveCursorBy(int steps);
    void shiftSelection(SlotDistance);
    void showVelocityOfNoteAtCursor();
    void goThroughHistory(std::optional<HistoryStep> (Editor::*undoOrRedo)());
    void showWhatChanged(const std::optional<HistoryStep>&, const PlayPosition& before);
    void movePlayheadTo(int step);
    void startPlaying();
    bool stopPlaying(); ///< False when the engine refuses, and the song plays on.
    Press holdNotes(const SlotRect&);
    const Note* noteAt(SlotPosition) const;
    void sayNothingToPlay();
    void tellModeChanged();

    Editor& editor;
    LiveEngine& engine;
    const HeardPlayhead& heard;
    juce::ChangeBroadcaster& heardChanges;
    juce::ChangeBroadcaster& songChanges;
    Toggles& toggles;

    PlayPosition shown; // Always step 0. An edit can take it out of the song, so read shownNow().
    SlotPosition cursorPosition;
    SlotRect selectedSlots;
    std::optional<SlotBlock> clipboard;
    Velocity nextVelocity{Velocity::highest};
    InstrumentNumber currentInstrument{1};
    DragAction chosenDragAction = DragAction::move;
    bool writing = true;

    PlayOptions playOptions;
    /// From the moment the engine accepts Play until it accepts Stop, or runs out of steps to play.
    bool playing = false;
    PlayPosition waitingPlayhead;         // Where the playhead is while nothing plays.
    std::optional<PlayPosition> followed; // What was heard last, since Play.
    bool hasEnteredPattern = false;       // Playback has, and it is not on screen yet because of a drag.
    bool dragging = false;

    LiveRecorder recorder;
    bool recordOn = false;
    Press recordedPress = Press::none; // The last key that was recorded.
    int recordedTrack = 0;

    HeldNotes held;
    Press slotPress = Press::none;
    Press stepPress = Press::none;
    const Press beatPreviews = held.newPress(); // Shared by all steps that sound for a beat.
    HeldSlider groupedSlider = nullptr;         // Whose undo group is open.

    // What the listeners were told last.
    bool toldPlaying = false;
    PlayPosition toldPlayhead;

    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Workspace)
};

} // namespace iconsequence
