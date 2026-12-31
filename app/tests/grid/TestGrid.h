#pragma once

#include "app.h"
#include "grid/GridArea.h"

#include <vector>

namespace iconsequence::test {

inline constexpr SlotPosition lastSlot{trackCount - 1, stepCount - 1}; // At the bottom right.

float loudest(const std::vector<float>& sound);
int upwardSwings(const std::vector<float>& sound); // In step with the pitch.

// Presses, drags and lets go, as the mouse or one finger would.
// JUCE may report the last movement with the release alone, so that can be tested too.
class Finger {
public:
    explicit Finger(juce::Component& componentToTouch) : touched(componentToTouch) {}

    void press(juce::Point<float> point, int millisecondsLater = 1000); // Later than the press before it.
    void dragTo(juce::Point<float> point);
    void release() { releaseAt(now); }
    void releaseAt(juce::Point<float> point);
    void moveWithNothingPressed(juce::Point<float> point);
    void leave(); // Goes away from the component, with nothing pressed.
    void changeKeys(int keys); // Holds only these from now on. The buttons and the pointer stay as they are.
    void turnWheel(juce::Point<float> point, const juce::MouseWheelDetails&, juce::ModifierKeys mods = {});

    juce::MouseInputSource source = juce::Desktop::getInstance().getMainMouseSource();
    juce::ModifierKeys held = juce::ModifierKeys::leftButtonModifier; // Buttons, and keys such as Shift.

private:
    juce::MouseEvent eventAt(juce::Point<float> point, bool isDrag, juce::ModifierKeys mods) const;

    juce::Component& touched;
    juce::Point<float> pressedAt, now;
    juce::Time time;
};

// A grid with everything behind it, but no window and no sound device.
class TestGrid : private PanelHost {
public:
    TestGrid();

    void put(SlotPosition, const Slot&);
    void openBusyPattern();
    void openPattern(const SlotGrid&);
    void openPattern(const SlotGrid&, Song); // With the sounds, the tempo and the shuffle of this song.
    int addColumn(); // Four empty patterns, at the end of the song. Returns their place.
    SlotGrid slots() const { return context.workspace.shownSlots(); }
    SlotGrid slotsAt(int place) const;
    juce::Point<float> centreOf(SlotPosition slot) const { return grid.slotPlaces().slot(slot).getCentre(); }

    void tap(SlotPosition);
    void pressTwice(SlotPosition); // As fast as a double click, and still down after it.
    void pressPen(SlotPosition);
    void pressRight(SlotPosition); // Holds the right button down, also for whatever the finger does next.
    void pressMiddle(SlotPosition); // The same with the middle button.
    void dragToPoint(SlotPosition from, juce::Point<float> to);
    void drag(SlotPosition from, SlotPosition to) { dragToPoint(from, centreOf(to)); }
    void dragHolding(int modifiers, SlotPosition from, SlotPosition to);
    void selectBox(SlotPosition from, SlotPosition to) // Also when there is a note where it begins.
    {
        dragHolding(juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier, from, to);
    }
    void type(const juce::KeyPress&);

    // Lets this much sound go by, without a sound device, and returns the left side of it.
    std::vector<float> hear(int frames);
    float listen(int frames) { return loudest(hear(frames)); }
    // Half a second, which is longer than any fade-out, and then whether anything can still be heard.
    bool isSounding();

    // Plays from the start of the song, without a sound device, until this place is heard.
    void playUntilHeard(int place);

    // Delivers the change messages that the app would get from its message loop.
    void settle();

private:
    void openPanel(const juce::String&, std::unique_ptr<juce::Component>) override {}
    void closePanel() override {}

public:
    AppModel model{std::make_unique<juce::PropertySet>()};
    AppContext context{model.contextWith(*this)};
    GridArea grid{context};
    Finger finger{grid};
};

// The song has seven instruments. It may refuse a note with any other.
struct SevenInstrumentGrid : TestGrid {
    SevenInstrumentGrid();
};

} // namespace iconsequence::test
