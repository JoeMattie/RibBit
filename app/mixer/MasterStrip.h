#pragma once

#include "PlacesOfChain.h"
#include "VolumeControl.h"

namespace iconsequence::mixer {

// The strip of Master: the places for its own effects, and under them its volume. The whole song goes through them.
class MasterStrip final : public VolumeControl {
public:
    MasterStrip();

    PlacesOfChain& effects() { return places; }
    // Not while a picture stands there. The name of the strip is right above the fader then.
    void showPlaces(bool);
    void forgetInput(); // The list that a plus has opened as well.

    void resized() override;

private:
    PlacesOfChain places{Rack::master};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MasterStrip)
};

} // namespace iconsequence::mixer
