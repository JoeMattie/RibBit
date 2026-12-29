#pragma once

#include "HeardTones.h"

namespace iconsequence::mixer {

// The ground under the curve of an EQ or a filter: the scale, and how loud each tone is at the moment. The low tones
// are at the left, and above the middle a tone gets louder.
class TonePlot {
public:
    explicit TonePlot(juce::Rectangle<int> bounds); // With the numbers at the left and below.
    static TonePlot withoutNumbers(juce::Rectangle<float> area);

    juce::Rectangle<float> area() const { return inside; } // Without them.

    float xOf(double hertz) const;
    float yOf(double decibels) const;
    juce::Point<float> placeOf(double hertz, double decibels) const { return {xOf(hertz), yOf(decibels)}; }

    double hertzAt(float x) const { return HeardTones::lowestHertz * timesHigher(x - inside.getX()); }
    // What a way to the right or upwards means.
    double timesHigher(float right) const;
    double decibelsLouder(float up) const;

    void paint(juce::Graphics&, const HeardTones::Levels&) const;

private:
    void paintTones(juce::Graphics&, const HeardTones::Levels&) const;
    void paintScale(juce::Graphics&) const;

    juce::Rectangle<float> inside;
};

} // namespace iconsequence::mixer
