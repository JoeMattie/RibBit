#pragma once

#include "VolumeControl.h"

namespace iconsequence::mixer {

// The strip of one track: its volume, with MUTE and SOLO under the fader.
class TrackStrip final : public VolumeControl {
public:
    // The number counts from 1, as on screen.
    explicit TrackStrip(int number);

    void show(const TrackSettings&);

    // A button was pressed. It only lights up or goes out when show() says so.
    std::function<void()> onMute;
    std::function<void()> onSolo;

    void resized() override;

private:
    void add(juce::TextButton&, juce::Colour whenOn, const juce::String& name, const juce::String& explanation);

    juce::TextButton mute{"MUTE"};
    juce::TextButton solo{"SOLO"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackStrip)
};

} // namespace iconsequence::mixer
