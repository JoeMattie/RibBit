#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// A button on a pedal with a word on it, such as Low, Band and High. A lit one has another colour.
class PedalButton final : public juce::TextButton {
public:
    PedalButton(const juce::String& text, std::shared_ptr<const PedalDesign>, size_t place);

    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

private:
    const std::shared_ptr<const PedalDesign> design;
    const size_t index;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PedalButton)
};

} // namespace iconsequence::mixer
