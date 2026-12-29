#pragma once

#include "LevelMeters.h"
#include "VolumeFader.h"

namespace iconsequence {

/// How loud a person hears RibBit, in the upper row of controls and so within reach while the mixer is closed. Master
/// in the mixer is another volume, which belongs to the song. It is a fader of the mixer that lies on its side, and the
/// meter in it shows what comes out at last.
class ListeningVolumeControl final : public juce::Component {
public:
    ListeningVolumeControl(ListeningVolume&, const HeardPlayhead&);

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void moveWithSound();

    ListeningVolume& listeningVolume;
    const HeardPlayhead& heard;
    const std::unique_ptr<mixer::VolumeFader> fader;
    mixer::LevelMeters meters;
    juce::TimedCallback meterPace{[this] { moveWithSound(); }};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ListeningVolumeControl)
};

} // namespace iconsequence
