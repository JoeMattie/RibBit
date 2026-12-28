#pragma once

#include "EffectControls.h"

namespace iconsequence::mixer {

// One place of the rack: what stands there with its settings, or a large plus to put an effect there.
class EffectCard final : public juce::Component {
public:
    // The number counts from 1, as on screen.
    explicit EffectCard(int number);

    void show(const Effect&);
    void forgetInput(); // Forgets a drag. For another song, which it was not meant for.

    std::vector<BoxOfSetting> boxes() const; // Of all kinds of effects.

    std::function<void(const Effect&)> onReplace; // Something was put in or taken out.
    std::function<void(const EffectButton&)> onPress;
    std::function<void()> onSwitch;    // On was pressed.
    std::function<void()> beforePress; // For a last call of show().

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class PlusButton final : public juce::Button {
    public:
        explicit PlusButton(const juce::String& placeName);
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    };

    bool isEmpty() const { return kindOf(shown) == nullptr; }
    void openListOfKinds();

    Effect shown;
    juce::OwnedArray<EffectControls> controls; // As in effectKinds().
    juce::TextButton onButton{"On"};
    juce::TextButton takeOut{juce::String::charToString(0xd7)}; // A cross. There is no room for a word.
    PlusButton plus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectCard)
};

} // namespace iconsequence::mixer
