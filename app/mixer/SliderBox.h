#pragma once

#include "MixerSlider.h"

namespace iconsequence::mixer {

// A slider as a box that fills up from the left, with its amount at the right and its name, if it has one, at the left.
//
// It moves by as much as the finger or the mouse does, to the right or up, wherever that began. A tap alone changes
// nothing. A double-click returns it to its usual amount.
class SliderBox final : public MixerSlider {
public:
    struct Range {
        int lowest, highest, usual;
    };

    // Without a name, an amount of 0 stays blank, so that the boxes in use stand out from the many that are not.
    SliderBox(const juce::String& label, const Range&, std::function<juce::String(int)> textOf);

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void enablementChanged() override;

private:
    int changeByWheel(float turned, bool isSmooth) override;

    const juce::String label;
    const int forTwoNotches;   // How much two notches of the mouse wheel change.
    double notYetScrolled = 0; // The part of the wheel's turn that did not add up to a whole number.
    juce::Point<float> slipped; // The part of the movement that could still have been a tap.
    bool isMoving = false;      // Since the last press.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SliderBox)
};

} // namespace iconsequence::mixer
