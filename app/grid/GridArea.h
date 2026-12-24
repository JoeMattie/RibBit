#pragma once

#include "../controls/Workspace.h"
#include "GridPicture.h"

namespace iconsequence {

struct AppContext;

// The 8 by 32 grid. It turns fingers, the mouse and keys into calls to the Workspace, and draws what the
// Workspace holds. The rules for editing are in the core and in the Workspace, not here.
class GridArea final : public juce::Component,
                       private Workspace::Listener,
                       private Toggles::Listener,
                       private juce::ChangeListener,
                       private juce::KeyListener,
                       private juce::FocusChangeListener {
public:
    explicit GridArea(AppContext&);
    ~GridArea() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    juce::MouseCursor getMouseCursor() override;
    void parentHierarchyChanged() override;

    bool keyPressed(const juce::KeyPress&) override;
    bool keyPressed(const juce::KeyPress&, juce::Component*) override;
    void globalFocusChanged(juce::Component* focused) override;

    const grid::GridLayout& slotPlaces() const { return places; }
    const grid::GridPicture& shownPicture() const { return shown; }

private:
    // A press is a tap until it reaches another slot. From then on it is one kind of drag, also when it comes back.
    // Only the second press on a note sets its length from the start.
    enum class PressKind { tap, selectionBox, block, noteLength };

    // One finger, or the mouse, from press to release. Other fingers are ignored meanwhile.
    struct GridPress {
        juce::MouseInputSource finger;
        PatternId pattern;
        SlotRect selectionBefore;
        SlotPosition from;
        SlotPosition to;
        juce::Point<float> start; // Exactly, for a selection box.
        juce::Point<float> now;
        juce::Time pressed;

        // Settled when it becomes a drag. Keys and the Move/Copy button make no difference after that.
        PressKind kind = PressKind::tap;
        SlotRect grabbed{};
        DragAction action = DragAction::move;

        SlotDistance distance() const;
        int noteLength() const;
    };

    struct Click {
        PatternId pattern;
        SlotPosition slot;
        juce::Time pressed;
    };

    bool isFollowing(const juce::MouseEvent&) const;
    bool isSecondPress(const std::optional<Click>& lastClick, SlotPosition, const juce::MouseEvent&) const;
    bool canBeGrabbed(SlotPosition) const;
    void dragTo(juce::Point<float>, const juce::ModifierKeys& held);
    void beginDrag(const juce::ModifierKeys& held);
    void drawSelection(const GridPress&);
    void drop(const GridPress&);
    void setLength(const GridPress&);
    void cancelPress();
    void showWhatTheReleaseWillDo(grid::GridPicture&) const;
    grid::GridPicture pictureNow() const;
    void refresh();

    void shownPatternChanged() override;
    void selectionChanged() override;
    void playheadMoved() override { refresh(); }
    void modeChanged() override { refresh(); }
    void togglesChanged() override { refresh(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }

    Workspace& workspace;
    Toggles& toggles;
    juce::ChangeBroadcaster& songChanges;

    grid::GridLayout places;
    std::optional<GridPress> press;
    std::optional<Click> click; // The last press, if it was let go on the slot where it began.
    grid::GridPicture shown;    // After everything that it is made from.

    // Keys work wherever the focus is, unless something like a text field wants them first.
    juce::Component::SafePointer<juce::Component> keySource;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GridArea)
};

} // namespace iconsequence
