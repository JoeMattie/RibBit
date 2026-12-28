#pragma once

#include "SwitchedStrip.h"

namespace iconsequence::mixer {

// The strip of the four tracks that a row of patterns plays: their volume together, with MUTE and SOLO. They send
// nothing together, so the space above stays free.
class GroupStrip final : public SwitchedStrip {
public:
    // Rows count from 0.
    explicit GroupStrip(int row);

    void show(const TrackGroupSettings&);
    // Whether the label stands right above the fader, as on the strips of the tracks.
    void showLabelAtFader(bool);

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GroupStrip)
};

} // namespace iconsequence::mixer
