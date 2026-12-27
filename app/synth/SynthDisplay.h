#pragma once

#include "EnvelopeShape.h"
#include "OpenInstrument.h"

namespace iconsequence {

// What the sound of the open instrument looks like: one cycle of its wave above, and below it a whole note, as loud as
// the envelope makes it and filled with that wave. It follows every change, also in the middle of a drag, and the part
// that changes lights up for a moment.
//
// A click does nothing yet. Each part has a rectangle of its own, so drawing a wave can be added here.
class SynthDisplay final : public juce::Component, private juce::Timer {
public:
    explicit SynthDisplay(const OpenInstrument&);

    // Call when the song or the open instrument changed.
    void refresh();

    void paint(juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    enum class Part { none, wave, envelope };

    struct ShownWave {
        Waveform waveform;
        double width;

        bool operator==(const ShownWave&) const = default;
    };

    ShownWave waveNow() const;
    EnvelopeShape envelopeNow() const;
    juce::Rectangle<int> boundsOf(Part) const;
    void lightUp(Part);
    void paintLight(juce::Graphics&) const;
    void paintWave(juce::Graphics&, juce::Rectangle<float>) const;
    void paintEnvelope(juce::Graphics&, juce::Rectangle<float>) const;
    std::vector<juce::Point<float>> waveInside() const; // As loud as the envelope makes it.
    void timerCallback() override { lightUp(Part::none); }

    const OpenInstrument& instrument;
    std::optional<OpenInstrument::SoundAt> sound;
    ShownWave wave;
    EnvelopeShape envelope;
    Part lit = Part::none;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SynthDisplay)
};

} // namespace iconsequence
