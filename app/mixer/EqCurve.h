#pragma once

#include "core/model/Eq.h"

namespace iconsequence::mixer {

// How much louder or quieter an EQ makes each tone. The low ones are at the left. Each band has a point with its
// number, and the chosen one shows what it does alone.
class EqCurve final : public juce::Component {
public:
    EqCurve();

    void show(const Eq&);
    void choose(int band);
    // Where a tone that gets louder by so much lies in the picture.
    juce::Point<float> placeOf(double hertz, double decibels) const { return {xOf(hertz), yOf(decibels)}; }

    void setSampleRate(double); // Of the sound device, because very high bands sound a little different with each.

    void paint(juce::Graphics&) override;
    void resized() override { workOut(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    using Gains = std::array<float, Eq::bandCount>; // In decibels, of each band.

    juce::Rectangle<float> plot() const;
    float xOf(double hertz) const;
    float yOf(double decibels) const;
    juce::Point<float> pointOf(int band) const;
    void workOut();

    void paintScale(juce::Graphics&) const;
    void paintCurves(juce::Graphics&) const;
    void paintPoint(juce::Graphics&, int band) const;

    Eq shown;
    int chosen = 0;
    double sampleRate = 48000;
    std::vector<Gains> columns; // From the left to the right end of the plot.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EqCurve)
};

// The number of a band in a circle, the same on the curve and on the settings of the band.
void drawBandNumber(juce::Graphics&, int band, juce::Point<float> middle, bool isChosen);

} // namespace iconsequence::mixer
