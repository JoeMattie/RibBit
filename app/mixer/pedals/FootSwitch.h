#pragma once

#include "../RackButton.h"
#include "PedalDesign.h"

namespace iconsequence::mixer {

// On, which every effect has. On a pedal it is a switch for the foot with a lamp, or one that slides, and elsewhere a
// button. Where another part of the pedal is the switch, that has the mouse and the look, and this is for the keyboard
// and screen readers.
class FootSwitch final : public RackButton {
public:
    using RackButton::RackButton;

    void standOn(std::shared_ptr<const PedalDesign>); // Null for what is no pedal.

    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    void paintOverChildren(juce::Graphics&) override;

private:
    void paintForFoot(juce::Graphics&, bool isPressed);
    void paintSlide(juce::Graphics&, const PedalDesign::SlideSwitch&);

    std::shared_ptr<const PedalDesign> design;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FootSwitch)
};

} // namespace iconsequence::mixer
