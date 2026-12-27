#pragma once

#include "../midi/MidiKeyboards.h"

namespace iconsequence {

// Names the MIDI keyboards, and says which ones RibBit cannot use or has lost. It only shows, and nothing here can be
// pressed. Names that do not fit lose letters in the middle. The tooltip and screen readers have the whole text.
class MidiKeyboardField final : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int height = 56; // For a name of the usual size and three lines of label text.

    MidiKeyboardField() = default;

    void show(const KeyboardNames&);

    void paint(juce::Graphics&) override;

private:
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    KeyboardNames names;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiKeyboardField)
};

} // namespace iconsequence
