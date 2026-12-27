#pragma once

#include "MidiKeyboardField.h"
#include "OverloadLine.h"

namespace iconsequence {

// The large panel for choosing the sound device and its buffer, with the numbers that matter for a
// sound check. Every choice takes effect at once. It also names the MIDI keyboards, and the last line shows what one of
// them sends, for finding out what its keys and knobs are called.
class SoundSettings final : public juce::Component,
                            private juce::ChangeListener,
                            private MidiKeyboards::Listener,
                            private juce::Timer {
public:
    SoundSettings(SoundOutput&, MidiKeyboards&);
    ~SoundSettings() override;

    void resized() override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override { refresh(); }
    void midiCame(int, const juce::MidiMessage&, std::chrono::microseconds) override { showMidi(); }
    void midiKeyboardGone(int) override { showMidi(); }
    void midiKeyboardsChanged() override { showMidi(); }

    void refresh();
    void showMidi();
    void showDevices();
    void showBufferSizes(const SoundStatus&);
    void choose(const std::function<void(SoundChoice&)>& change);

    SoundOutput& sound;
    MidiKeyboards& midi;
    juce::StringArray devicesInMenu; // An empty name is the system's own choice.
    juce::Array<int> buffersInMenu;  // In frames. 0 is Automatic.
    juce::Label deviceLabel, bufferLabel, keyboardsLabel, status, midiStatus;
    juce::ComboBox device, buffer;
    juce::ToggleButton lowLatency{"Shorter delay"};
    MidiKeyboardField keyboards;
    juce::TextButton resetDropouts{"Reset dropouts"};
    OverloadLine overload; // The page has only room for a few words.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundSettings)
};

} // namespace iconsequence
