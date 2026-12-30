#pragma once

#include "../SliderBox.h"
#include "PedalDesign.h"

namespace iconsequence::mixer {

// A slider on a pedal, with its name and its amount. The cap moves by as much as the hand does, wherever in the field
// that began. All else is as with the boxes.
class PedalSlider final : public SliderBox {
public:
    PedalSlider(const juce::String& name, const Range&, std::function<juce::String(int)> textOf,
                std::shared_ptr<const PedalDesign>, size_t place);

    const PedalDesign::Slider& place() const { return design->sliders[index]; }
    juce::Point<float> capOnPedal(); // Where the cap stands now.

    bool hitTest(int x, int y) override { return y < place().field.getHeight() && !design->remove.contains(x + getX(), y + getY()) && SliderBox::hitTest(x, y); }
    void paint(juce::Graphics&) override;
    void enablementChanged() override;
    void paintOverChildren(juce::Graphics&) override {} // The edge of a note comes with that of the keyboard.

private:
    AfterTap afterTap() const override { return AfterTap::catchesUp; }

    const juce::String name;
    const std::shared_ptr<const PedalDesign> design;
    const size_t index;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PedalSlider)
};

} // namespace iconsequence::mixer
