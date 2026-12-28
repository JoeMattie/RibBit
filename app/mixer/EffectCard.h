#pragma once

#include "EffectControls.h"
#include "pedals/FootSwitch.h"

namespace iconsequence::mixer {

// One place of the rack: what stands there with its settings, or a large plus to put an effect there. An effect that
// has a large view has the button Edit. While that view is open, the card stands beside it, and the button leads back.
class EffectCard final : public juce::Component, public juce::SettableTooltipClient {
public:
    // The number counts from 1, as on screen.
    explicit EffectCard(int number);

    void show(const Effect&);
    bool hasRadar() const { return std::holds_alternative<Compressor>(shown); }
    void showSquashed(float decibels); // How much quieter a compressor makes the sound at this moment, on its radar.
    bool hasOcean() const { return std::holds_alternative<Reverb>(shown); }
    void showNeedle(float decibels); // How loud a reverb is at this moment, on its gauge.
    void swimOn(double seconds);     // The fish in its window. They rest while it is switched off.
    void setSampleRate(double);      // Of the sound device.
    void showLargeViewOpen(bool, const juce::String& hint = {}); // The hint stands in the card meanwhile.
    void focusEdit() { edit.grabKeyboardFocus(); }
    void forgetInput(); // Forgets a drag. For another song, which it was not meant for.

    std::vector<SliderBox*> boxes() const; // Of all kinds of effects.

    std::function<void(SliderBox&, const Effect&)> onChange; // A box was moved, and this is the effect with it.
    std::function<void(const Effect&)> onReplace;            // Something was put in or taken out, or a button pressed.
    std::function<void()> onSwitch;                          // On was pressed.
    std::function<void()> onEdit;                            // Edit was pressed, or the same button as the way back.
    std::function<void()> beforePress;                       // For a last call of show().

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class PlusButton final : public juce::Button {
    public:
        explicit PlusButton(const juce::String& placeName);
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    };

    // A cross, because there is no room for a word. On a pedal it stands right on the material.
    class RemoveButton final : public juce::TextButton {
    public:
        RemoveButton() : TextButton(juce::String::charToString(0xd7)) {}
        void standOn(std::shared_ptr<const PedalDesign>); // Null for what is no pedal.
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    private:
        std::shared_ptr<const PedalDesign> pedal;
    };

    bool isEmpty() const { return kindOf(shown) == nullptr; }
    bool hasLargeView() const { return !isEmpty() && kindOf(shown)->makeLargeView != nullptr; }
    void openListOfKinds();
    void changeKind();
    void paintPedal(juce::Graphics&);

    Effect shown;
    SoundNow sound;
    juce::OwnedArray<EffectControls> controls; // As in effectKinds().
    std::shared_ptr<const PedalDesign> pedal; // Null while a box stands here, or nothing.
    FootSwitch onButton{"On"};
    juce::TextButton edit;
    RemoveButton takeOut;
    PlusButton plus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectCard)
};

} // namespace iconsequence::mixer
