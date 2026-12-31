#pragma once

#include "EffectSettings.h"
#include "RackButton.h"
#include "SliderBox.h"
#include "pedals/ListScreen.h"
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
    // Screen readers say the title before the name of each setting.
    EffectControls(const EffectKind&, const juce::String& title);
    void setNote(const juce::String&); // Stands under the rows, and a screen reader says it.
    ~EffectControls() override;

    void show(const Effect&); // Whatever stands in the place now.
    void forgetInput();
    PedalParts* partsOfPedal() const { return parts.get(); } // Null as below.

    // For an effect with several bands. The others hide, and a drag of one of their sliders ends. This does not call
    // onChooseBand, which is for a hand on the slider that chooses the band.
    void chooseBand(int band);
    std::function<void(int band)> onChooseBand = [](int) {};

    std::vector<BoxOfSetting> boxes() const;
    std::vector<SliderBox*> allSliders() const; // Also the one that chooses the band, which is no setting.
    std::vector<ButtonOfSetting> rackButtons() const;
    std::shared_ptr<const PedalDesign> design() const { return pedal; } // Null for a box with rows.

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    std::unique_ptr<SliderBox> boxFor(const char* name, const SliderBox::Range&, juce::String (*text)(int),
                                      size_t placeOnPedal) const;
    // Returns how a hand changes it, for its tooltip.
    juce::String add(SliderBox&, const char* explanation, size_t placeOnPedal);
    void add(const EffectSetting&, const juce::String& title, size_t placeOnPedal);
    void addChoiceOfBand();
    void addList(size_t placeOnPedal);
    void add(const EffectButton&, const juce::String& title, size_t placeOnPedal);
    void handOverKeyboard(const EffectRow&, int firstBox);
    void handOverButtonKeyboard(const EffectRow&, int firstButton);
    void light(int button, bool isOn);
    void paintButtons(juce::Graphics&) const;
    bool isHere() const { return shown.index() == kind.usual.index(); }
    // Whether it is the one of its row that is shown.
    bool isInTurn(const EffectRow&, const EffectSetting&) const;
    int rowHeight() const;

    const EffectKind& kind;
    const std::shared_ptr<const PedalDesign> pedal;
    const std::unique_ptr<PedalParts> parts; // Null for a pedal with sliders, and for no pedal.
    Effect shown;
    juce::String note;
    std::unique_ptr<SliderBox> outputVolume; // Shown by EffectBar.
    std::unique_ptr<SliderBox> choiceOfBand; // Null for an effect without bands.
    int band = 0;
    juce::OwnedArray<ListScreen> lists;
    // Both are in the order of the rows.
    juce::OwnedArray<SliderBox> sliders;
    juce::StringArray waysToChange; // For the tooltip of each slider.
    juce::OwnedArray<RackButton> buttons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectControls)
};

} // namespace iconsequence::mixer
