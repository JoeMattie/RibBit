#pragma once

#include "MidiKeyboardField.h"

namespace iconsequence {

// The section of the settings about MIDI keyboards. It names them, and the last line shows what one of them sends, for
// finding out what its keys and knobs are called.
class MidiSettings final : public juce::Component, private MidiKeyboards::Listener {
public:
    explicit MidiSettings(MidiKeyboards&);
    ~MidiSettings() override;

    void resized() override;

private:
    void midiCame(int, const juce::MidiMessage&, std::chrono::microseconds) override { refresh(); }
    void midiKeyboardGone(int) override { refresh(); }
    void midiKeyboardsChanged() override { refresh(); }

    void refresh();

    MidiKeyboards& midi;
    juce::Label heading, status;
    MidiKeyboardField keyboards;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiSettings)
};

} // namespace iconsequence
