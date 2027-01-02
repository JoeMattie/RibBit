#include "MasterStrip.h"
#include "TrackStrip.h"

namespace iconsequence::mixer {

MasterStrip::MasterStrip() : VolumeControl("Master", "Master volume", Song{}.masterVolume)
{
    addAndMakeVisible(places);
}

void MasterStrip::forgetInput()
{
    VolumeControl::forgetInput();
    places.closeList();
}

void MasterStrip::showPlaces(bool areShown)
{
    places.setVisible(areShown);
    constexpr int roomForHeading = 13;
    placeLabel(areShown ? 0 : TrackStrip::spaceAboveDeck + 4 - roomForHeading);
}

void MasterStrip::resized()
{
    places.setBounds(SwitchedStrip::areaOfSends(getWidth(), getHeight()));
    placeFader(TrackStrip::spaceAboveDeck);
}

} // namespace iconsequence::mixer
