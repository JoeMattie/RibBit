#pragma once

#include "EffectControls.h"

namespace iconsequence::mixer {

// The settings of an EQ, with a box for each band.
class EqBands final : public juce::Component {
public:
    EqBands();
    ~EqBands() override;

    void show(const Effect&);
    void choose(int band);
    void forgetInput();

    std::vector<SliderBox*> boxes() const;

    std::function<void(int band)> onTouch; // Somebody pressed something in the box of this band, or moved it.
    std::function<void(SliderBox&, const Effect&)> onChange;
    std::function<void(const Effect&)> onPress;
    std::function<void()> beforePress;

    void resized() override;

private:
    class Band;

    juce::OwnedArray<Band> bands;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EqBands)
};

} // namespace iconsequence::mixer
