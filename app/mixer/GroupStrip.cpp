#include "GroupStrip.h"
#include "../look/SilentTrackText.h"

namespace iconsequence::mixer {

GroupStrip::GroupStrip(int row)
    : SwitchedStrip(look::tracksInRow(row), "Tracks " + look::tracksInRow(row), TrackGroupSettings{}.volume,
                    "these four tracks", "these four tracks and others on solo")
{
    explain("Volume of tracks " + look::tracksInRow(row) + " together", "Their own faders stay as they are.");
}

void GroupStrip::show(const TrackGroupSettings& settings)
{
    VolumeControl::show(settings.volume);
    showSwitches(settings.mute, settings.solo);
}

void GroupStrip::showLabelAtFader(bool isAtFader)
{
    placeLabel(isAtFader ? aboveOnlySend : 0);
}

} // namespace iconsequence::mixer
