#pragma once

#include "EffectSettings.h"
#include "RackButton.h"
#include "SliderBox.h"
#include "pedals/PedalButton.h"
#include "pedals/PedalParts.h"
#include "pedals/PedalSlider.h"

#include <map>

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

// The settings of one kind of effect in one place of the rack, or some of them. They hide while something else stands
// there. They never go away, because a hand may still hold one of them.
class EffectControls final : public juce::Component {
public:
    // Screen readers say the title before the name of each setting. The height has room for that many rows.
    EffectControls(const EffectKind&, const juce::String& title, int rowsInHeight = 5);
    ~EffectControls() override;

    void show(const Effect&);           // Whatever stands in the place now.
    void showHint(const juce::String&); // In the place of the note of the effect. Empty to show that again.
    void forgetInput();

    std::vector<BoxOfSetting> boxes() const;
    std::vector<ButtonOfSetting> rackButtons() const;
    const std::shared_ptr<const PedalDesign>& design() const { return pedal; } // Null for a box with rows.

    // For a large view, whose boxes cannot change an automation note yet. onChange gets the effect with what was moved.
    void changeEffectAsWhole();
    // Only for what has no id. A box was moved, and this is the effect with it. Or a button was pressed.
    std::function<void(SliderBox&, const Effect&)> onChange;
    std::function<void()> beforePress; // For a last call of show().
    std::function<void(const EffectButton&)> onPress;
    const Effect& effect() const { return shown; }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    std::unique_ptr<SliderBox> boxFor(const EffectSetting&, size_t placeOnPedal) const;
    void add(const EffectSetting&, size_t placeOnPedal);
    void add(const EffectButton&);
    void connect(const EffectSetting&, SliderBox&);
    void changeWith(const EffectSetting&, SliderBox&);
    void takeBack(const EffectSetting&, SliderBox&);
    void press(const EffectButton&);
    void handOverKeyboard(const EffectRow&, int firstBox);
    bool isHere() const { return shown.index() == kind.usual.index(); }
    int rowHeight() const;

    const EffectKind& kind;
    const int rowsInHeight;
    const std::shared_ptr<const PedalDesign> pedal;
    const std::unique_ptr<PedalParts> parts; // Null for a pedal with sliders, and for no pedal.
    Effect shown;
    juce::String hint;
    // Both are in the order of the rows.
    juce::OwnedArray<SliderBox> sliders;
    juce::OwnedArray<RackButton> buttons;
    std::map<const SliderBox*, Effect> beforeDrag; // As it was at the last press of each box.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectControls)
};

} // namespace iconsequence::mixer
