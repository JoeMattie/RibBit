#pragma once

#include "EffectPresets.h"
#include "../synth/SmallButtons.h"

namespace iconsequence::mixer {

// The row right above the effects while the mixer is open: number and name of the effect that was touched last, with
// arrows to the one before it and the one after. An empty place of the rack has a number, too, but the arrows pass by
// those of Master, because they stand in its strip. Beside that stands the preset that this effect has, with arrows as
// well. All of it is where the editor of an instrument has the same for its sound.
class EffectBar final : public juce::Component {
public:
    EffectBar();

    void show(const Song&, int place, const PresetInUse&, bool isListOpen); // As in PlaceOfEffect.h.
    void focusPreset() { preset.grabKeyboardFocus(); }

    // An arrow or the name was pressed. The name is for an effect that has slid out of view.
    std::function<void(int place)> onGoTo = [](int) {};
    std::function<void(int direction)> onStepPreset = [](int) {}; // 1 for the next one, and -1.
    std::function<void()> onPreset = [] {};                       // Its name was pressed.

    void resized() override;

private:
    // The number stands out from the name.
    class NameButton final : public juce::Button {
    public:
        NameButton();
        void show(const juce::String& number, const Effect&);

    private:
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

        juce::String place, kind, shortKind; // No kind for an empty place.
    };

    void allow(juce::Button&, bool isThereOne);

    int shown = 0;
    std::optional<int> before, after; // Where the arrows lead.
    ArrowButton previous{"Previous effect", ArrowButton::Points::left};
    NameButton name;
    ArrowButton next{"Next effect", ArrowButton::Points::right};
    ArrowButton previousPreset{"Previous preset", ArrowButton::Points::left};
    SoundNameButton preset{"Preset"};
    ArrowButton nextPreset{"Next preset", ArrowButton::Points::right};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectBar)
};

} // namespace iconsequence::mixer
