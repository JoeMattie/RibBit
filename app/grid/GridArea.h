#pragma once

#include "../controls/Workspace.h"
#include "GridPicture.h"
#include "PitchDrag.h"
#include "PitchWheel.h"
#include "PlayheadLine.h"

namespace iconsequence {

struct AppContext;

// The 8 by 32 grid. It turns fingers, the mouse and keys into calls to the Workspace, and draws what the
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
    juce::MouseCursor getMouseCursor() override;
    juce::String getTooltip() override { return tooltipAt(getMouseXYRelative().toFloat()); }
    void parentHierarchyChanged() override;

    bool keyPressed(const juce::KeyPress&) override;
    bool keyPressed(const juce::KeyPress&, juce::Component*) override;
    void globalFocusChanged(juce::Component* focused) override;

    const grid::GridLayout& slotPlaces() const { return places; }
    const grid::GridPicture& shownPicture() const { return shown; }
    PlayheadLine& playheadLine() { return line; }
    juce::String tooltipAt(juce::Point<float>) const; // Why a track is silent, on its number.

private:
    // How a press begins, until it moves.
    //   tap, rightClick: becomes a drag, selectionBox or block, once it reaches another slot.
    //   secondPress: on a note that was just clicked. The first movement decides between pitch and carriedStop.
    // A drag then stays what it is, also when it comes back.
    enum class PressKind { tap, rightClick, secondPress, selectionBox, block, pitch, carriedStop };

    // One finger, or the mouse, from press to release. Other fingers are ignored meanwhile.
    struct GridPress {
        juce::MouseInputSource finger;
        PatternId pattern;
        Identity patternIdentity;
        SlotRect selectionBefore;
        SlotPosition from;
        Slot contents; // Of that slot at the press. A key can put something else there before the first movement.
        SlotPosition to;
        juce::Point<float> start; // Exactly, for a selection box.
        juce::Point<float> now;
        juce::Time pressed;
        int clickCounter = 0; // Of the whole app, so that a press on another control between two shows.
        PressKind kind;

        // Settled when it becomes a drag. Keys and the Move/Copy button make no difference after that.
        bool startsOnFilledSlot = false;
        SlotRect grabbed{};
        DragAction action = DragAction::move;

        std::optional<grid::PitchDrag> pitchDrag{}; // Only for a pitch.

        bool isDrag() const;
        SlotDistance distance() const;
    };

    struct Click {
        PatternId pattern;
        Identity patternIdentity;
        int clickCounter = 0;
        SlotPosition slot;
        juce::Time pressed;
        Slot contents; // As the click left it. A note that came there since then was not clicked yet.
    };

    // What the wheel does over one note until it rests. It is one step to undo.
    struct WheelRun {
        SlotPosition slot;
        Identity patternIdentity;
        std::shared_ptr<const Song> song; // As the last notch left it, so that any other change shows.
        grid::PitchWheel wheel{};
    };

    // Two opposite corners of a selection box.
    struct BoxCorners {
        juce::Point<float> start, now;
    };

    bool isFollowing(const juce::MouseEvent&) const;
    PressKind kindOfPress(const std::optional<Click>& lastClick, SlotPosition, const juce::MouseEvent&,
                          int clickCounter) const;
    void dragTo(juce::Point<float>, const juce::ModifierKeys& held);
    void beginDrag(const juce::ModifierKeys& held);
    void decideWhatToDrag(juce::Point<float>);
    void dragPitchTo(juce::Point<float>, bool byOctaves);
    Command changeOfPitch(const GridPress&) const;
    std::optional<SlotPosition> landingOfStop(const GridPress&) const;
    void eraseOrCopyInto(SlotPosition);
    BoxCorners boxCorners(const GridPress&) const;
    void drawSelection(const GridPress&);
    void drop(const GridPress&);
    void savePitch(const GridPress&);
    void turnPitch(SlotPosition, Pitch from, Pitch to);
    bool isWheelRunOn(SlotPosition) const;
    void leaveNoteToOthers();
    void endWheelRun();
    void dropStop(const GridPress&);
    void cancelPress();
    void showWhatTheReleaseWillDo(grid::GridPicture&) const;
    grid::GridPicture pictureNow() const;
    void refresh();

    void shownPatternChanged() override;
    void selectionChanged() override;
    void playheadMoved() override { refresh(); }
    void modeChanged() override { refresh(); }
    void togglesChanged() override { refresh(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void updateDescription();
    void repaintAlsoOutside(juce::Rectangle<int>);

    const Editor& editor;
    Workspace& workspace;
    Toggles& toggles;
    juce::ChangeBroadcaster& songChanges;

    grid::GridLayout places;
    std::optional<GridPress> press;
    std::optional<Click> click; // The last press, if it was let go on the slot where it began.
    std::optional<WheelRun> wheelRun;
    bool isWheelIgnored = false; // Until it rests, because another pattern came under the pointer.
    juce::TimedCallback wheelRests{[this] {
        endWheelRun();
        isWheelIgnored = false;
    }};
    grid::GridPicture shown; // After everything that it is made from.
    PlayheadLine line;

    // Keys work wherever the focus is, unless something like a text field wants them first.
    juce::Component::SafePointer<juce::Component> keySource;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GridArea)
};

} // namespace iconsequence
