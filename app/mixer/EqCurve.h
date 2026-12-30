#pragma once

#include "EqPoints.h"
#include "synth/mix/WatchedPlaces.h"

namespace iconsequence::mixer {

// How much louder or quieter an EQ makes each tone. The low ones are at the left. Each band has a point with its
// number, and the chosen one shows what it does alone. Behind them stands how loud each tone is at the moment.
class EqCurve final : public EqPoints {
public:
    EqCurve();

    void showTones(const HeardTones::Levels&); // Behind the curve.
    void showReaction(const EqBandReactions&); // How far reacting bands are toward their Gain.
    void setSampleRate(double); // Of the sound device, because very high bands sound a little different with each.

    // Where a tone that gets louder by so much lies in the picture.
    juce::Point<float> placeOf(double hertz, double decibels) const { return plot().placeOf(hertz, decibels); }

    void paint(juce::Graphics&) override;
    void resized() override { workOut(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    using Gains = std::array<float, Eq::bandCount>; // In decibels, of each band.

    TonePlot plot() const override { return TonePlot{getLocalBounds()}; }
    juce::Point<float> visiblePointOf(int band) const override;
    float reach() const override { return point::reach; }
    void settingsHaveChanged() override;

    juce::String inWords() const;
    void workOut();
    void paintCurves(juce::Graphics&) const;
    void paintPoint(juce::Graphics&, int band) const;

    double sampleRate = 48000;
    EqBandReactions reactions{};
    std::vector<Gains> columns;       // From the left to the right end of the plot (live).
    std::vector<Gains> targetColumns; // Non-empty while any band has a Threshold.
    HeardTones::Levels tones = HeardTones{}.levels();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EqCurve)
};

} // namespace iconsequence::mixer
