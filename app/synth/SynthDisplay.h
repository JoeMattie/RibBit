#pragma once

#include "OpenInstrument.h"

namespace iconsequence {

// What the sound of the open instrument looks like: one cycle of its wave, with its width. It follows every change,
// also in the middle of a drag, and lights up for a moment.
//
// A click does nothing yet. The wave has a rectangle of its own, so drawing into it can be added here.
class SynthDisplay final : public juce::Component, private juce::Timer {
public:
    explicit SynthDisplay(const OpenInstrument&);

    // Call when the song or the open instrument changed.
    void refresh();

    void paint(juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    struct Shown {
        Waveform waveform;
        double width;

        bool operator==(const Shown&) const = default;
    };

    Shown fromInstrument() const;
    juce::Rectangle<float> waveArea() const;
    void paintWave(juce::Graphics&) const;
    void timerCallback() override;

    const OpenInstrument& instrument;
    std::optional<OpenInstrument::SoundAt> sound;
    Shown shown;
    bool isLit = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SynthDisplay)
};

} // namespace iconsequence
