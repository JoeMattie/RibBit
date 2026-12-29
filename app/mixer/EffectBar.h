#pragma once

#include "../synth/SmallButtons.h"

namespace iconsequence::mixer {

// The row right above the effects while the mixer is open: number and name of the effect that was touched last, with
// arrows to the one before it and the one after. An empty place has a number, too. These buttons stand at the left. The
// rest of the row is for what belongs to this effect.
class EffectBar final : public juce::Component {
public:
    EffectBar();

    void show(int place, const Effect&); // The place counts from 0.

    // An arrow or the name was pressed. The name is for an effect that has slid out of view.
    std::function<void(int place)> onGoTo = [](int) {};

    void resized() override;

private:
    // The number stands out from the name.
    class NameButton final : public juce::Button {
    public:
        NameButton();
        void show(const juce::String& number, const juce::String& effect); // Without a name for an empty place.

    private:
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

        juce::String place, kind;
    };

    void allow(ArrowButton&, bool isThereOne);

    int shown = 0;
    ArrowButton previous{"Previous effect", ArrowButton::Points::left};
    NameButton name;
    ArrowButton next{"Next effect", ArrowButton::Points::right};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectBar)
};

} // namespace iconsequence::mixer
