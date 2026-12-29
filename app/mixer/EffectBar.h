#pragma once

#include "PlaceOfEffect.h"
#include "../controls/KeysField.h"
#include "../synth/SmallButtons.h"

namespace iconsequence::mixer {

// The row right above the effects while the mixer is open: number and name of the effect that was touched last, with
// arrows to the one before it in its rack and the one after. An empty place has a number, too. These buttons stand at
// the left. The rest of the row is for what belongs to this effect, after the field with the hotkeys: the row lies over
// the one beside Cut.
class EffectBar final : public juce::Component {
public:
    explicit EffectBar(PanelHost&);

    void show(const Song&, int place); // As in PlaceOfEffect.h.

    // An arrow or the name was pressed. The name is for an effect that has slid out of view.
    std::function<void(int place)> onGoTo = [](int) {};

    void resized() override;

private:
    // The number stands out from the name. There is room for the short name of a place, as on the pedals.
    class NameButton final : public juce::Button {
    public:
        NameButton();
        void show(int place, const Effect&);

    private:
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

        juce::String place, kind, shortKind; // No kind for an empty place.
        bool isLongPlace = false;            // Such as "13-16 FX 4", which gets smaller letters.
    };

    void step(int place);
    void allow(ArrowButton&, bool isThereOne);

    int shown = 0;
    std::optional<int> before, after; // Where the arrows lead.
    ArrowButton previous{"Previous effect", ArrowButton::Points::left};
    NameButton name;
    ArrowButton next{"Next effect", ArrowButton::Points::right};
    KeysField hotkeys;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectBar)
};

} // namespace iconsequence::mixer
