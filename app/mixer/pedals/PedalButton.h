#pragma once

#include "../RackButton.h"
#include "PedalDesign.h"

namespace iconsequence::mixer {

// A button on a pedal with a word or a sign on it, such as Low, Band and High. A lit one has another colour. Its
// picture lies below it, where EffectControls draws it, because its front and its shadow reach out of the field.
class PedalButton final : public RackButton {
public:
    PedalButton(const juce::String& text, const juce::String& explanation, bool isOneOfSeveral,
                std::shared_ptr<const PedalDesign>, size_t place);

    size_t placeOnPedal() const { return index; }
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    void paintOverChildren(juce::Graphics&) override {} // The edge of a note comes with that of the keyboard.

private:
    const std::shared_ptr<const PedalDesign> design;
    const size_t index;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PedalButton)
};

} // namespace iconsequence::mixer
