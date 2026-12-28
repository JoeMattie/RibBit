#pragma once

#include "EffectSettings.h"
#include "SliderBox.h"

namespace iconsequence::mixer {

// One place of the rack: what stands there with its settings, or a large plus to put an effect there.
class EffectCard final : public juce::Component {
public:
    // The number counts from 1, as on screen.
    explicit EffectCard(int number);

    void show(const Effect&);
    void forgetInput(); // Forgets a drag. For another song, which it was not meant for.

    const juce::OwnedArray<SliderBox>& boxes() const { return settings; }

    std::function<void(SliderBox&, const Effect&)> onChange; // A box was moved, and this is the effect with it.
    std::function<void(const Effect&)> onReplace;            // Something was put in or taken out.
    std::function<void()> onSwitch;                          // On was pressed.

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class PlusButton final : public juce::Button {
    public:
        explicit PlusButton(const juce::String& placeName);
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    };

    void changeWith(const DelaySetting&, SliderBox&);

    Effect shown;
    juce::OwnedArray<SliderBox> settings; // As in delaySettings(). Hidden while no delay stands here.
    juce::TextButton onButton{"On"};
    juce::TextButton takeOut{juce::String::charToString(0xd7)}; // A cross. There is no room for a word.
    PlusButton plus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectCard)
};

} // namespace iconsequence::mixer
