#pragma once

#include "VolumeControl.h"

namespace iconsequence {

/// How loud a person hears RibBit, in the upper row of controls and so within reach while the mixer is closed. Master
/// in the mixer is another volume, which belongs to the song. This one looks like the numbers beside it, so a click on
/// its slider jumps there.
class ListeningVolumeControl final : public mixer::VolumeControl {
public:
    explicit ListeningVolumeControl(ListeningVolume&);

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ListeningVolumeControl)
};

} // namespace iconsequence
