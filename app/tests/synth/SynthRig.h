#pragma once

#include "../Messages.h"
#include "../controls/Rig.h"
#include "synth/SynthPage.h"

namespace iconsequence::test {

// A few controls of every kind, so that the tests do not depend on what the synth can do today.
std::span<const ControlInfo> smallTable();
const ControlInfo& smallTableControl(std::string_view id);

// Presets for those: "Plain" (nothing set), "Low" (a number and a choice set) and "Thud" (a drum).
const std::vector<Preset>& smallPresets();

// Lets real time pass and delivers what comes up in it, such as the end of a short note.
void wait(int milliseconds);

// The mouse or one finger on a component. It never moves the real mouse. As in the app, a press goes to the child
// at that place, and what follows goes there too, until the child is gone.
class Pointer {
public:
    explicit Pointer(juce::Component& componentToTouch) : touched(componentToTouch) {}

    void press(juce::Point<float> point);
    void press() { press(touched.getLocalBounds().toFloat().getCentre()); }
    void moveBy(float right, float down);
    void release();
    void releaseAfter(float right, float down); // The system did not report this movement on its own.
    void tap();
    void doubleTap();
    void turnWheel(float notches);

    // The next press comes this long after the last one. No real time passes.
    void waitAfterPress(int milliseconds) { time = pressTime + juce::RelativeTime::milliseconds(milliseconds); }

private:
    juce::MouseEvent event(juce::ModifierKeys) const;

    juce::Component& touched;
    juce::Component::SafePointer<juce::Component> pressed;
    juce::Point<float> pressedAt, now;
    juce::Time pressTime, time{1'000'000};
    int clickCount = 0;
    bool hasMoved = false;
};

// What a screen reader calls it. JUCE reads out the text of a button that has no title.
juce::String nameOf(const juce::Component&);
juce::Button& buttonNamed(juce::Component& parent, const juce::String& name);
void press(juce::Component& parent, const juce::String& name);

// Sends a key the way a window would: to this component, and to its parents until one of them uses it.
bool typeKey(juce::Component& focused, const juce::KeyPress&);

// The synth page without a window or a sound device, on a song with one instrument that is "Plain".
struct SynthRig : Rig {
    explicit SynthRig(std::span<const ControlInfo> table = smallTable(),
                      const std::vector<Preset>& builtIn = smallPresets());

    SynthPage& openPage(SynthPage::Shows = SynthPage::Shows::controls);
    void closePage() { page.reset(); }

    // Delivers the messages that the app would get from its message loop.
    void settle();

    const Instrument& sound() const { return *instrument.sound(); }
    double valueOf(std::string_view id) const;

    ControlTile* tile(std::string_view id);
    ChoiceButtons* choices(std::string_view id);
    juce::Button& inTitle(const juce::String& name) { return buttonNamed(page->titleRow(), name); }
    juce::String shownSoundName(); // On the button in the title row.

    // Whether anything can still be heard after the time that the longest fade-out here takes.
    bool isStillSounding();

    OwnPresetsInMemory own;
    PresetList presets;
    OpenInstrument instrument;
    std::unique_ptr<SynthPage> page;
};

} // namespace iconsequence::test
