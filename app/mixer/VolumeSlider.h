#pragma once

#include "../controls/WheelNotches.h"
#include "MixerSlider.h"

namespace iconsequence::mixer {

// A slider for a volume from 0 to 100%. The amount is the position squared, so 25% is in the middle. One notch of the
// mouse wheel is 1%. A double-click returns it to its usual amount.
class VolumeSlider : public MixerSlider {
public:
    VolumeSlider(SliderStyle, Volume usual);

    Volume volume() const { return Volume::clamped(amount()); }
    void show(Volume volume) { showAmount(volume.value()); }

protected:
    // From 0 at the lowest amount to 1 at the highest.
    static double positionOf(double amount);

private:
    static juce::NormalisableRange<double> squareLaw();
    int changeByWheel(float turned, bool isSmooth) override { return notches.add(turned, isSmooth); }

    WheelNotches notches;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VolumeSlider)
};

} // namespace iconsequence::mixer
