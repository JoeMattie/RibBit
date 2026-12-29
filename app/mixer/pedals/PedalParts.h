#pragma once

#include "../RackButton.h"
#include "../SliderBox.h"
#include "ViewsOfPumper.h"
#include "core/model/Effects.h"

namespace iconsequence::mixer {

// For a pedal that has other controls than sliders. Each setting still has a SliderBox, as on every pedal: for the
// keyboard, for screen readers, and for the way into the song. How that looks and what a hand does is up to this. It
// covers the pedal, and only its controls hear of the mouse.
class PedalParts : public juce::Component {
public:
    PedalParts() { setInterceptsMouseClicks(false, true); }

    // For one setting. Its bounds are set, as a place on the pedal. The row counts those with settings, and this
    // outlives the box.
    virtual std::unique_ptr<SliderBox> boxFor(const juce::String& name, const SliderBox::Range&,
                                              std::function<juce::String(int)> textOf, size_t row) = 0;

    // For a part that switches the whole effect, as this button does. The design has a name for it then. The function
    // says whether what moves by itself has to be there at once.
    virtual void switchWith(RackButton&, std::function<bool()> /*showsLessMovement*/) {}

    virtual void show(const Effect&) = 0; // All boxes show it already.

    // For a screen with several views, and a key that goes through them.
    std::function<void()> onView = [] {};
    virtual void showView(ViewOfPumper) {}

    // How strongly lights that go with the beat of the song shine while the effect is on, from 0 to 1.
    virtual void glow(float /*strength*/) {}

    // For a light that flashes with each note of the track that the effect listens to, from 0 to 1.
    virtual void flash(float /*strength*/) {}

    // Such as FX 1. Screen readers say it before the name of a key that is no setting.
    virtual void nameWith(const juce::String& /*place*/) {}

    // Right on the body, below the screen and all that is written on the pedal.
    virtual void paintBelowScreen(juce::Graphics&) const {}

    // Something else can stand in this place from now on. What a hand still holds here was not meant for that.
    virtual void forgetInput() = 0;

    // For the tooltip of each setting.
    virtual juce::String howToChange(const juce::String& usual) const = 0;
};

} // namespace iconsequence::mixer
