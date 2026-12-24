#pragma once

#include "app.h"
#include "grid/GridArea.h"

namespace iconsequence::test {

// Presses, drags and lets go, as the mouse or one finger would.
class Finger {
public:
    explicit Finger(juce::Component& componentToTouch) : touched(componentToTouch) {}

    void press(juce::Point<float> point);
    void dragTo(juce::Point<float> point);
    void release();

private:
    juce::MouseEvent eventAt(juce::Point<float> point, bool isDrag) const;

    juce::Component& touched;
    juce::Point<float> pressedAt, now;
};

// A grid with everything behind it, but no window and no sound device.
class TestGrid : private PanelHost {
public:
    TestGrid();

    void put(SlotPosition, const Slot&);
    const Pattern& pattern() const { return context.workspace.shownPattern(); }
    juce::Point<float> centreOf(SlotPosition slot) const { return grid.slotPlaces().slot(slot).getCentre(); }

    void tap(SlotPosition);
    void dragToPoint(SlotPosition from, juce::Point<float> to);
    void drag(SlotPosition from, SlotPosition to) { dragToPoint(from, centreOf(to)); }
    void type(const juce::KeyPress&);

    // Plays from the start of the song, without a sound device, until this pattern is heard.
    void playUntilHeard(PatternId);

    // Delivers the change messages that the app would get from its message loop.
    void settle();

private:
    void openPanel(const juce::String&, std::unique_ptr<juce::Component>) override {}
    void closePanel() override {}

    AppModel model{std::make_unique<juce::PropertySet>()};

public:
    AppContext context{model.contextWith(*this)};
    GridArea grid{context};
    Finger finger{grid};
};

} // namespace iconsequence::test
