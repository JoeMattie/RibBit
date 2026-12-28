#pragma once

#include "EnvelopeShape.h"
#include "OpenInstrument.h"
#include "WaveDrawing.h"

namespace iconsequence {

// What the open oscillator looks like: one cycle of its wave above, and below it a whole note, as loud as the envelope
// makes it and filled with that wave. It follows every change, also in the middle of a drag, and the part that changes
// lights up for a moment.
//
// While somebody draws a wave, there is nothing but that wave. One stroke is a whole wave, and the next one takes its
// place.
class SynthDisplay final : public juce::Component, private juce::Timer {
public:
    SynthDisplay(const OpenInstrument&, WaveDrawing&);

    // Somebody has drawn another wave. The song has it by now.
    std::function<void()> onDraw = [] {};

    // Call when the song or the open instrument changed, and when drawing has begun or ended.
    void refresh();
    // The same when automation may have changed the sound, up to once per screen refresh. Then nothing lights up.
    void followHeard();

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    enum class Part { none, wave, envelope };

    WaveLook waveNow() const;
    EnvelopeShape envelopeNow() const;
    juce::Rectangle<int> boundsOf(Part) const;
    void show(bool lightsUp);
    void lightUp(Part);
    juce::Rectangle<float> drawingArea() const;
    juce::Point<float> placeOf(const juce::MouseEvent&) const;
    void paintFrame(juce::Graphics&) const;
    void paintDrawing(juce::Graphics&) const;
    void paintStroke(juce::Graphics&, juce::Rectangle<float>) const;
    void paintLight(juce::Graphics&) const;
    void paintWave(juce::Graphics&, const WaveLook&, juce::Rectangle<float>, float strength = 1) const;
    void paintEnvelope(juce::Graphics&, juce::Rectangle<float>) const;
    std::vector<juce::Point<float>> waveInside() const; // As loud as the envelope makes it.
    void timerCallback() override { lightUp(Part::none); }

    // By the mouse or the first finger. Others do nothing until it is up.
    struct Drawn {
        WaveStroke stroke;
        int finger;
    };

    const OpenInstrument& instrument;
    WaveDrawing& drawing;
    std::optional<OpenInstrument::OscillatorAt> sound;
    WaveLook wave;
    EnvelopeShape envelope;
    Part lit = Part::none;
    bool showsDrawing = false;
    std::optional<Drawn> drawn; // While the button or the finger is down.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SynthDisplay)
};

} // namespace iconsequence
