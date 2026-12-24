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

    using juce::Component::keyPressed;
    bool keyPressed(const juce::KeyPress&, juce::Component*) override;
    using juce::Component::keyStateChanged;
    bool keyStateChanged(bool isKeyDown, juce::Component*) override;
    void globalFocusChanged(juce::Component* focused) override;

    const grid::GridLayout& slotPlaces() const { return places; }
    const grid::GridPicture& shownPicture() const { return shown; }

private:
    // One finger, or the mouse, from press to release. Other fingers are ignored meanwhile.
    struct Drag {
        juce::MouseInputSource finger;
        SlotPosition from;
        SlotPosition to;
        bool movesSelection;
        SlotRect selection; // As this drag left it. When it differs, a key or a button has changed it.
    };

    bool isFollowing(const juce::MouseEvent&) const;
    void dragTo(SlotPosition);
    SlotDistance dragDistance() const;
    void cancelDrag();
    void letGoOfEverything();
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
    std::optional<Drag> drag;
    bool arrowHoldsNotes = false; // The notes of the step that an arrow key went to sound until it is let go.
    grid::GridPicture shown;      // After everything that it is made from.

    // Keys work wherever the focus is, unless something like a text field wants them first.
    juce::Component::SafePointer<juce::Component> keySource;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GridArea)
};

} // namespace iconsequence
