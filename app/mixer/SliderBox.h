#pragma once

#include "MixerSlider.h"

namespace iconsequence::mixer {

// A slider as a box that fills up from the left, with its amount at the right and its name, if it has one, at the left.
//
// It moves by as much as the finger or the mouse does, to the right or up, wherever that began. A tap alone changes
// nothing. A double-click returns it to its usual amount.
class SliderBox : public MixerSlider {
public:
    struct Range {
        int lowest, highest, usual;
        // For the mouse wheel. More than 1 only for a time or a frequency, where 1 at a time would take too long.
        int perNotch = 1;
        // Below 1, small amounts get more of the way of the hand. It is the skew factor of juce::Slider.
        double skew = 1;
    };

    // Without a name, an amount of 0 stays blank, so that the boxes in use stand out from the many that are not. See
    // showZero().
    SliderBox(const juce::String& label, const Range&, std::function<juce::String(int)> textOf);

    // Shows this instead of the amount, as long as nobody moves the box. For a setting that stands between two amounts.
    void showExactly(const juce::String& text);

    // Says 0 faintly in a box without a name, to show that one can drag there.
    void showZero(bool);

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    std::function<void()> onPress = [] {};
    void mouseDown(const juce::MouseEvent& event) override
    {
        MixerSlider::mouseDown(event);
        if (event.mods.isLeftButtonDown() && !rightClick.hasUsedPress())
            onPress();
    }
    void mouseDrag(const juce::MouseEvent&) override;
    void enablementChanged() override;

private:
    virtual AfterTap afterTap() const { return AfterTap::staysBehind; }

    const juce::String label;
    juce::String exactText; // Of exactAmount. Empty when there is none.
    int exactAmount = 0;
    bool saysZero = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SliderBox)
};

} // namespace iconsequence::mixer
