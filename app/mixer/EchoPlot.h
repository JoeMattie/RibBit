#pragma once

#include "SentHistory.h"

namespace iconsequence::mixer {

// The ground under the echoes of a delay: a line of steps with the sound at its left end. Later is farther to the
// right. The left side of the sound stands up from the middle, and the right side hangs down from it.
class EchoPlot {
public:
    static constexpr int steps = 32; // Twice the longest time, so the first two echoes always have a place.

    explicit EchoPlot(juce::Rectangle<int> bounds); // With the words at the left and below.

    juce::Rectangle<float> area() const { return inside; } // Without them.
    juce::Rectangle<float> rowOfWords(bool isLeft) const;  // Above the echoes of the left side, or below the others.

    float xOf(float stepsAfterSound) const { return inside.getX() + beforeSound + stepsAfterSound * stepWidth(); }
    float stepWidth() const;
    float middle() const { return inside.getCentreY(); }

    // As in the tube of the pedal, half as loud is more than half as tall. 1 is as tall as there is room.
    float tallest() const;
    float heightOf(float level) const;
    float levelAt(float height) const;

    void paint(juce::Graphics&, const SentHistory&) const;

private:
    static constexpr float beforeSound = 24;

    void paintSound(juce::Graphics&, const SentHistory&) const;
    void paintScale(juce::Graphics&) const;
    void paintWords(juce::Graphics&) const;

    juce::Rectangle<float> inside;
};

} // namespace iconsequence::mixer
