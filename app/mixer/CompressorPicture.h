#pragma once

#include "SquashHistory.h"
#include "ThresholdLine.h"

namespace iconsequence::mixer {

// The last seconds of the sound in a compressor. Grey is what stays of it, and on top of that stands in orange what
// was squashed. The threshold is a line across it. The bar at the right shows how much is squashed at the moment, and
// its number the most of the last second.
class CompressorPicture final : public juce::Component {
public:
    // Both have to outlive it.
    CompressorPicture(const SquashHistory&, const EffectSetting& threshold);

    ThresholdLine& threshold() { return line; }

    void show(const Compressor&);
    void soundMoved(); // The history has something new.

    juce::Rectangle<int> plot() const;
    juce::Rectangle<int> bar() const;

    void paint(juce::Graphics&) override;
    void resized() override;
    // Wherever the pointer stands, it turns the threshold.
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    juce::String inWords();
    float yOf(float decibels) const;
    float barAt(float squashed) const;
    void paintSound(juce::Graphics&) const;
    void paintScale(juce::Graphics&) const;
    void paintUnderPlot(juce::Graphics&) const;
    void paintBar(juce::Graphics&) const;

    const SquashHistory& history;
    ThresholdLine line;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompressorPicture)
};

// Under the picture at the left. Empty while there was no sound.
juce::String loudestInWords(const std::optional<SquashHistory::Loudest>&);

} // namespace iconsequence::mixer
