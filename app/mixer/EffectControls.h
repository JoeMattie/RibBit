#pragma once

#include "EffectSettings.h"
#include "SliderBox.h"

namespace iconsequence::mixer {

// The settings of one kind of effect in one place of the rack. They hide while something else stands there. They never
// go away, because a hand may still hold one of them.
class EffectControls final : public juce::Component {
public:
    // Screen readers say the title before the name of each setting.
    EffectControls(const EffectKind&, const juce::String& title);

    void show(const Effect&); // Whatever stands in the place now.
    void forgetInput();

    const juce::OwnedArray<SliderBox>& boxes() const { return sliders; }

    std::function<void(SliderBox&, const Effect&)> onChange; // A box was moved, and this is the effect with it.
    std::function<void()> beforePress;                       // For a last call of show().
    std::function<void(const Effect&)> onPress;              // A button was pressed, and this is the effect with it.

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void add(const EffectSetting&);
    void add(const EffectButton&);
    void changeWith(const EffectSetting&, SliderBox&);
    void press(const EffectButton&);
    bool isHere() const { return kindOf(shown) == &kind; }
    int rowHeight() const;

    const EffectKind& kind;
    Effect shown;
    // Both are in the order of the rows.
    juce::OwnedArray<SliderBox> sliders;
    juce::OwnedArray<juce::TextButton> buttons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectControls)
};

} // namespace iconsequence::mixer
