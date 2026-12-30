#pragma once

#include "PlacesOfChain.h"
#include "SwitchedStrip.h"

namespace iconsequence::mixer {

// The strip of the four tracks that a row of patterns plays: the places for their own effects, and under them their
// volume together, with MUTE and SOLO.
class GroupStrip final : public SwitchedStrip {
public:
    // Rows count from 0.
    GroupStrip(int row, GlassSign& switchGlass);

    void show(const TrackGroupSettings&);
    PlacesOfChain& effects() { return places; }
    // Not while a picture stands there. The label is right above the fader then, as on the strips of the tracks.
    void showPlaces(bool);
    void forgetInput(); // The list that a plus has opened as well.

    void resized() override;

private:
    PlacesOfChain places;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GroupStrip)
};

} // namespace iconsequence::mixer
