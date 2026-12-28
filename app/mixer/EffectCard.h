#pragma once

#include "EffectControls.h"

namespace iconsequence::mixer {

// One place of the rack: what stands there with its settings, or a large plus to put an effect there. An effect that
// has a large view has the button Edit. While that view is open, the card stands beside it, and the button leads back.
class EffectCard final : public juce::Component {
public:
    // The number counts from 1, as on screen.
    explicit EffectCard(int number);

    void show(const Effect&);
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

    bool isEmpty() const { return kindOf(shown) == nullptr; }
    bool hasLargeView() const { return !isEmpty() && kindOf(shown)->makeLargeView != nullptr; }
    void openListOfKinds();

    Effect shown;
    juce::OwnedArray<EffectControls> controls; // As in effectKinds().
    juce::TextButton onButton{"On"};
    juce::TextButton edit;
    juce::TextButton takeOut{juce::String::charToString(0xd7)}; // A cross. There is no room for a word.
    PlusButton plus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectCard)
};

} // namespace iconsequence::mixer
