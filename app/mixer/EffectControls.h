#pragma once

#include "EffectSettings.h"
#include "RackButton.h"
#include "SliderBox.h"
#include "pedals/PedalButton.h"
#include "pedals/PedalParts.h"
#include "pedals/PedalSlider.h"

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
    void setNote(const juce::String&); // Instead of the one that the kind has.
    ~EffectControls() override;

    void show(const Effect&);           // Whatever stands in the place now.
    void showHint(const juce::String&); // In the place of the note. Empty to show that again.
    void forgetInput();

    std::vector<BoxOfSetting> boxes() const;
    std::vector<ButtonOfSetting> rackButtons() const;
    // Null for a box with rows.
    std::shared_ptr<const PedalDesign> design() const { return isBox ? nullptr : pedal; }
    // A pedal can make room for the large view of its effect. Then only its note or the hint stays.
    void standAsBox(bool);

    std::function<void()> beforePress; // For a last call of show().
    std::function<void(const EffectButton&)> onPress;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    std::unique_ptr<SliderBox> boxFor(const EffectSetting&, size_t placeOnPedal) const;
    void add(const EffectSetting&, size_t placeOnPedal);
    void add(const EffectButton&);
    void press(const EffectButton&);
    void handOverKeyboard(const EffectRow&, int firstBox);
    bool isHere() const { return shown.index() == kind.usual.index(); }
    int rowHeight() const;

    const EffectKind& kind;
    const int rowsInHeight;
    const std::shared_ptr<const PedalDesign> pedal;
    const std::unique_ptr<PedalParts> parts; // Null for a pedal with sliders, and for no pedal.
    Effect shown;
    juce::String note, hint;
    bool isBox = false; // Instead of the pedal.
    // Both are in the order of the rows.
    juce::OwnedArray<SliderBox> sliders;
    juce::StringArray waysToChange; // For the tooltip of each slider.
    juce::OwnedArray<RackButton> buttons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectControls)
};

} // namespace iconsequence::mixer
