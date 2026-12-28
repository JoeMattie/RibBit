#pragma once

#include "../Messages.h"
#include "../TimeGoesBy.h"
#include "../controls/Rig.h"
#include "synth/SynthPage.h"

namespace iconsequence::test {

// A few controls of every kind, so that the tests do not depend on what the synth can do today.
std::span<const ControlInfo> smallTable();
const ControlInfo& smallTableControl(std::string_view id);

// Presets for those: "Plain" (nothing set), "Low" (a number and a choice set) and "Thud" (a drum).
const std::vector<Preset>& smallPresets();

// For a control that somebody has tapped. It opens its field after 280 ms, and time goes by only until then.
bool fieldOpens(const ControlTile&);

// The mouse or one finger on a component. It never moves the real mouse.
class Pointer {
public:
    explicit Pointer(juce::Component& componentToTouch) : touched(componentToTouch) {}

    void press(juce::Point<float> point, int clicks = 1);
    void press() { press(touched.getLocalBounds().toFloat().getCentre()); }
    void moveBy(float right, float down);
    void release();
    void releaseAfter(float right, float down); // The system did not report this movement on its own.
    void tap();
    void doubleTap();
    // As JUCE reports it on Windows, and for 120 points of a trackpad.
    static constexpr float oneNotch = 60.0f / 256.0f;
    void turnWheel(int notches);    // An ordinary mouse sends one event for each.
    void turnWheelBy(float deltaY); // One event of a trackpad, whose size counts on every system.
    void turnWheel(const juce::MouseWheelDetails&, int keys = juce::ModifierKeys::noModifiers);

private:
    juce::MouseEvent event(juce::ModifierKeys) const;

    juce::Component& touched;
    juce::Point<float> pressedAt, now;
    int clickCount = 1;
    bool hasMoved = false;
};

// What a screen reader calls it. JUCE reads out the text of a button that has no title.
juce::String nameOf(const juce::Component&);
juce::Button& buttonNamed(juce::Component& parent, const juce::String& name);
void press(juce::Component& parent, const juce::String& name);
// The question before this one is deleted.
juce::String reallyDelete(const juce::String& sound, const juce::String& folder = "Custom 1");

int undoStepsIn(Editor&);

// Sends a key the way a window would: to this component, and to its parents until one of them uses it.
bool typeKey(juce::Component& focused, const juce::KeyPress&);

// The synth page without a window or a sound device, on a song with one instrument that is "Plain".
struct SynthRig : Rig {
    explicit SynthRig(std::span<const ControlInfo> table = smallTable(),
                      const std::vector<Preset>& builtIn = smallPresets());

    SynthPage& openPage(SynthPage::Shows = SynthPage::Shows::controls);
    void closePage() { page.reset(); }
    // Opens the line for a name, for a sound that goes into one of the person's own folders.
    void pressSaveAs(const juce::String& folder = "Custom 1");
    // Opens the folder of the sound with this name in the list, and presses the sound.
    void pressInList(const juce::String& name);

    // Delivers the messages that the app would get from its message loop.
    void settle();

    const Instrument& sound() const { return *instrument.sound(); }
    double valueOf(std::string_view id) const;

    ControlTile* tile(std::string_view id);
    ChoiceButtons* choices(std::string_view id);
    juce::Button& inTitle(const juce::String& name) { return buttonNamed(page->titleRow(), name); }
    juce::String shownSoundName(); // On the button in the title row.

    // Switches Armed on for the automation note in step 5 of the first track, and puts one there first if there is none.
    void armNote();
    ControlChanges inArmedNote() const { return app.workspace.shownAutomation().at(app.workspace.cursor()).changes; }

    // Whether anything can still be heard after the time that the longest fade-out here takes.
    bool isStillSounding();

    OwnPresetsInMemory own;
    PresetList presets;
    OpenInstrument instrument;
    std::unique_ptr<SynthPage> page;
};

} // namespace iconsequence::test
