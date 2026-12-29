#include "GroupStrip.h"
#include "../look/SilentTrackText.h"

namespace iconsequence::mixer {

GroupStrip::GroupStrip(int row)
    : SwitchedStrip(look::tracksInRow(row), "Tracks " + look::tracksInRow(row), TrackGroupSettings{}.volume,
                    "these four tracks", "these four tracks and others on solo",
                    {.fill = &look::Skin::muteOnGroup, .word = &look::Skin::textOnMuteOnGroup}),
      places(rackOfGroup(row))
{
    addAndMakeVisible(places);
    explain("Volume of tracks " + look::tracksInRow(row) + " together", "Their own faders stay as they are.");
}

void GroupStrip::show(const TrackGroupSettings& settings)
{
    VolumeControl::show(settings.volume);
    places.show(settings.effects);
    showSwitches(settings.mute, settings.solo);
}

void GroupStrip::showPlaces(bool areShown)
{
    places.setVisible(areShown);
    placeLabel(areShown ? 0 : aboveOnlySend);
}

void GroupStrip::forgetInput()
{
    SwitchedStrip::forgetInput();
    places.closeList();
}

void GroupStrip::resized()
{
    SwitchedStrip::resized();
    places.setBounds(areaOfSends(getWidth()));
}

} // namespace iconsequence::mixer
