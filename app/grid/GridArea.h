#pragma once

#include "../controls/Workspace.h"
#include "EraseStroke.h"
#include "GridPicture.h"
#include "PitchDrag.h"
#include "PitchWheel.h"
#include "PlayheadLine.h"

#include <functional>
#include <set>

namespace iconsequence {

struct AppContext;

// The grid of all tracks and steps. It turns fingers, the mouse and keys into calls to the Workspace, and draws what the
// Workspace holds. The rules for editing are in the core and in the Workspace, not here.
class GridArea final : public juce::Component,
                       public juce::TooltipClient,
                       private Workspace::Listener,
                       private Toggles::Listener,
                       private juce::ChangeListener,
                       private juce::KeyListener,
                       private juce::FocusChangeListener {
public:
    explicit GridArea(AppContext&);
    explicit GridArea(GridContext);
    ~GridArea() override;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void ignoreWheelUntilRest();
    void modifierKeysChanged(const juce::ModifierKeys& held) override;
    juce::MouseCursor getMouseCursor() override;
    juce::String getTooltip() override { return tooltipAt(getMouseXYRelative().toFloat()); }
    void parentHierarchyChanged() override;
    void lookAndFeelChanged() override;

    std::function<bool()> isRotateOn;
    bool hasModifiedRotatePress() const { return press && press->selectionKeys.modifiedRotate(); }
    std::function<void()> openAutomationGraph;
    std::function<bool()> deleteIfEditingPatterns;
    bool keyPressed(const juce::KeyPress&) override;
    bool keyPressed(const juce::KeyPress&, juce::Component*) override;
    using juce::Component::keyStateChanged;
    bool keyStateChanged(bool isPress, juce::Component*) override;
    void globalFocusChanged(juce::Component* focused) override;

    const grid::GridLayout& slotPlaces() const { return places; }
    void setSelectorColour(look::ColourName colour)
    {
        if (std::exchange(selectorColour, colour) != colour)
            refresh();
    }

    const grid::GridPicture& shownPicture() const { return shown; }
    const grid::TailsOnScreen& tailsOnScreen() const { return tails; }
    PlayheadLine& playheadLine() { return line; }
    // Why a track is silent, on its number. On the back, what an automation note changes.
    juce::String tooltipAt(juce::Point<float>) const;

    // For tests, which have no real keys.
    std::function<bool(int keyCode)> isKeyDown = juce::KeyPress::isKeyCurrentlyDown;
    std::function<juce::ModifierKeys()> modifiersNow = juce::ModifierKeys::getCurrentModifiersRealtime;

private:
    // How a press begins, until it moves.
    //   tap, secondPress, secondPressOnEmpty, cloneClick, rightClick: becomes a drag, selectionBox or block, at
    //   another slot.
    //   secondPress: on a filled slot. A sideways mouse drag paints or erases along the row.
    //   secondPressOnEmpty: on an empty slot that was just clicked. It places a stop unless it becomes a drag, and an
    //   automation note on the back.
    //   cloneClick: middle or Ctrl-left copies notes on release. Ctrl can still change during a drag.
    //   A right mouse drag on the note grid copies a filled slot or erases along the path from a gap.
    //   For the pen and automation, the first movement decides. To the left it becomes a selectionBox, and to the right an
    //   eraser. Up or down it becomes a pitch, also on a stop, which is a note from then on. A break is copied, and
    //   so is an automation note.
    // A drag then stays what it is, also when it comes back.
    enum class PressKind {
        tap,
        secondPress,
        secondPressOnEmpty,
        cloneClick,
        rightClick,
        rightClickOnFilled,
        paintNotes,
        eraseRow,
        rightStroke,
        rotate,
        copySlot,
        swapSlot,
        selectionBox,
        block,
        pitch,
        carriedStop,
        eraser
    };

    // One finger, or the mouse, from press to release. Other fingers are ignored meanwhile.
    struct GridPress {
        juce::MouseInputSource finger;
        ShownPatterns patterns;
        SlotRect selectionBefore;
        std::optional<SlotRect> selectionBeforeFirstClick{};
        SlotPosition from;
        SlotPosition to;
        juce::Point<float> start; // Exactly, for a selection box.
        juce::Point<float> now;
        PressTime pressed;
        PressButton button;
        PressKind kind;
        SelectionKeys selectionKeys{};
        bool isPlain = true; // No key was held.
        juce::ModifierKeys held{}; // Now. At the drop, they decide between Move and Clone.
        std::optional<FirstDirection> firstDirection{}; // Once it is more than the shaking of a hand.

        // Settled when it becomes a drag. The Move/Copy button makes no difference after that.
        bool startsOnFilledSlot = false;
        SlotRect grabbed{};
        DragAction actionWithoutKeys = DragAction::move;

        std::optional<Note> paintNote{};
        std::optional<Note> noteToClear{};          // A second mouse press, unless it becomes a drag.
        std::optional<grid::PitchDrag> pitchDrag{}; // Only for a pitch. Its first note is the one at from.
        std::optional<Note> insteadOfStop{};        // The new note there, if the pitch drag began on a stop.
        RightStroke stroke{};
        std::optional<int> erasedTo{};              // The last step that the eraser has emptied, once it has.

        DragAction action() const { return dragActionWith(button, held, actionWithoutKeys); }
        bool isTap() const;
        bool isDrag() const;
        bool onlyShakes(juce::Point<float> point) const;
        bool drawsBoxToTheLeft() const;
        SlotDistance distance() const;
        SlotRect erasedSlots() const;
    };

    struct Click {
        ShownPatterns patterns;
        SlotPosition slot;
        PressTime pressed;
        SlotRect selectionBefore;
        SideSlot contents; // As the click left it. A note that came there since then was not clicked yet.
    };

    // What the wheel does over one note until it rests. It is one step to undo.
    struct WheelRun {
        SlotPosition slot;
        ShownPatterns patterns;
        std::shared_ptr<const Song> song; // As the last notch left it, so that any other change shows.
        grid::PitchWheel wheel{};
        std::optional<Note> originalNote{};
    };

    bool isFollowing(const juce::MouseEvent&) const;
    PressKind kindOfPress(const std::optional<Click>& lastClick, SlotPosition, const juce::MouseEvent&) const;
    void pointAt(std::optional<SlotPosition>);
    void pressWithCopy(const juce::MouseEvent&);
    void beginSecondCorner(const juce::MouseEvent&);
    void dragTo(juce::Point<float>, const juce::ModifierKeys& held);
    void beginDrag(bool selectForRotate = false);
    juce::Point<float> strokePoint(juce::Point<float>) const;
    int rotationSteps(const GridPress&) const;
    Command strokeCommand(const GridPress&) const;
    bool beginRowEdit();
    Command editRow(const GridPress&) const;
    Command swapSlots(const GridPress&) const;
    Command copySlot(const GridPress&) const;
    void beginRightDrag(juce::Point<float>, bool hasLeftSlot);
    void turnStopIntoNote(juce::Point<float>);
    void eraseUpTo(float x);
    void letGoOfEraser(const GridPress&);
    SlotRect slotsMovingWith(SlotPosition) const;
    std::vector<NotePitch> notesMovingWith(SlotPosition) const;
    void dragPitchTo(juce::Point<float>, bool byOctaves);
    Command changeOfPitch(const GridPress&) const;
    std::optional<SlotPosition> landingOfSlot(const GridPress&) const;
    void rightClick(const GridPress&);
    SlotRect slotsInBox(const GridPress&) const;
    void drawSelection(const GridPress&);
    void drop(const GridPress&);
    void turnSlot(const Slot&, int steps);
    void applyWheelChange(const Command&);
    Command clearing(const SlotRect&) const;
    bool isWheelRunOn(SlotPosition) const;
    void leaveNoteToOthers();
    void endWheelRun();
    void putStop(SlotPosition);
    void cancelPress();
    void carry(SlotDistance);
    void endCarrying();
    void lookAtShift(juce::ModifierKeys);
    void restHeldArrows();
    void showAfter(grid::GridPicture&, const Command&);
    void showWhatTheReleaseWillDo(grid::GridPicture&);
    void showBlockLanding(grid::GridPicture&, const SlotRect& block, SlotDistance, DragAction);
    grid::GridPicture pictureNow();
    void refresh();

    void shownPlaceChanged() override;
    void selectionChanged() override;
    void erased() override;
    void playheadMoved() override { refresh(); }
    void heardControlsMoved() override;
    void modeChanged() override;
    void togglesChanged() override { refresh(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void updateDescription();
    void repaintAlsoOutside(juce::Rectangle<int>);

    const Editor& editor;
    Workspace& workspace;
    Toggles& toggles;
    juce::ChangeBroadcaster& songChanges;
    const HeardControls::Token showsSilentTracks = workspace.showInPlay(HeardControls::Part::muteAndSolo);

    grid::GridLayout places;
    std::optional<GridPress> press;
    std::optional<SlotPosition> pointed; // The slot under the mouse. A finger only points while it is down.
    bool hadCopyOnPointer = false;
    std::optional<juce::MouseInputSource> cornerFinger; // Its press has set the second corner for Select.
    std::optional<Click> click; // The last press, if it was let go on the slot where it began.
    std::optional<WheelRun> wheelRun;
    grid::PitchWheel rotationWheel;
    bool isWheelIgnored = false;
    juce::TimedCallback wheelRests{[this] {
        endWheelRun();
        wheelRests.stopTimer();
        rotationWheel = {};
        isWheelIgnored = false;
    }};
    // Runs from the first arrow with Shift until Shift is up, because nobody tells when that is.
    juce::TimedCallback shiftWatch{[this] { lookAtShift(modifiersNow()); }};
    grid::TailsOnScreen tails;
    grid::GlideLinesOnScreen glideLines;
    grid::GlideLinesOfDrag glideLinesOfDrag;
    juce::TimedCallback fading{[this] {
        refresh();
        if (workspace.redness() == 0)
            fading.stopTimer();
    }};
    look::ColourName selectorColour = &look::Skin::active;
    grid::GridPicture shown; // After everything that it is made from.
    PlayheadLine line;

    // Arrows that have placed the copy of Clone, or were down before it waited. They do nothing until they go up.
    std::set<int> arrowsAtRest;

    // Keys work wherever the focus is, unless something like a text field wants them first.
    juce::Component::SafePointer<juce::Component> keySource;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GridArea)
};

} // namespace iconsequence
