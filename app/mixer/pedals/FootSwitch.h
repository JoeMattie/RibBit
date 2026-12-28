#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// On, which every effect has. On a pedal it is a switch for the foot with a lamp, and elsewhere a button.
class FootSwitch final : public juce::TextButton {
public:
    using TextButton::TextButton;

    void standOn(std::shared_ptr<const PedalDesign>); // Null for what is no pedal.

    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

private:
    std::shared_ptr<const PedalDesign> design;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FootSwitch)
};

} // namespace iconsequence::mixer
