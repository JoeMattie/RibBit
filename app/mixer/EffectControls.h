#pragma once

#include "EffectSettings.h"
#include "RackButton.h"
#include "SliderBox.h"

namespace iconsequence::mixer {

// A slider of the rack, and what it sets.
struct BoxOfSetting {
    SliderBox& box;
    const EffectKind& kind;
    const EffectSetting& setting;
};

// The same for a button.
struct ButtonOfSetting {
    RackButton& button;
    const EffectButton& setting;
};

// The settings of one kind of effect in one place of the rack. They hide while something else stands there. They never
// go away, because a hand may still hold one of them.
class EffectControls final : public juce::Component {
public:
    // Screen readers say the title before the name of each setting.
    EffectControls(const EffectKind&, const juce::String& title);

    void show(const Effect&); // Whatever stands in the place now.
    void forgetInput();

    std::vector<BoxOfSetting> boxes() const;
    std::vector<ButtonOfSetting> rackButtons() const;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void add(const EffectSetting&);
    void add(const EffectButton&);
    bool isHere() const { return kindOf(shown) == &kind; }
    int rowHeight() const;

    const EffectKind& kind;
    Effect shown;
    // Both are in the order of the rows.
    juce::OwnedArray<SliderBox> sliders;
    juce::OwnedArray<RackButton> buttons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectControls)
};

} // namespace iconsequence::mixer
