#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// "The Wizard": an 8-slider pinball pedal for Distortion, with front apron arcade keys and flashing Shoot-mode bumpers.
inline constexpr int wizardDistortionWidth = 672;
inline const juce::Rectangle<int> wizardBumpersArea{44, 5, 92, 82};
std::shared_ptr<const PedalDesign> wizardDistortion();

} // namespace iconsequence::mixer
