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
    placeLabel(areShown ? 0 : TrackStrip::spaceForSends);
}

void MasterStrip::resized()
{
    places.setBounds(SwitchedStrip::areaOfSends(getWidth()));
    placeFader(TrackStrip::spaceForSends);
}

} // namespace iconsequence::mixer
