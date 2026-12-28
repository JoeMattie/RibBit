#pragma once

#include "VolumeControl.h"

namespace iconsequence::mixer {

// Stands beside the name of a track that MUTE or SOLO silences.
class SilentSign final : public juce::Component, public juce::SettableTooltipClient {
public:
    void paint(juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
};

// The strip of one track: its volume, with MUTE and SOLO under the number.
class TrackStrip final : public VolumeControl {
public:
    // The number counts from 1, as on screen.
    explicit TrackStrip(int number);

    // The last one says why MUTE or SOLO silences the track. It is empty while the track can be heard.
    void show(const TrackSettings&, const juce::String& whySilent);
    // The same as showInNote() for the two buttons.
    void showSwitchesInNote(bool isMuteInNote, bool isSoloInNote);

    // A button was pressed. It only lights up or goes out when show() says so.
    std::function<void()> onMute;
    std::function<void()> onSolo;

    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

private:
    void add(juce::TextButton&, look::ColourName whenOn, look::ColourName wordWhenOn, const juce::String& name,
             const juce::String& explanation);

    juce::TextButton mute{"MUTE"};
    juce::TextButton solo{"SOLO"};
    SilentSign silentSign;
    bool isMuteInNote = false, isSoloInNote = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackStrip)
};

} // namespace iconsequence::mixer
