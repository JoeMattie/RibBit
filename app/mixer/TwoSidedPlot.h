#pragma once

#include "SentHistory.h"

namespace iconsequence::mixer {

// The ground of a picture of the sound that goes into an effect. The sound itself stands at the left end, and later is
// farther to the right. The left side stands up from the middle, and the right side hangs down from it.
class TwoSidedPlot {
public:
    explicit TwoSidedPlot(juce::Rectangle<int> bounds); // With the words at the left and below.

    juce::Rectangle<float> area() const { return inside; } // Without them.
    juce::Rectangle<float> rowOfWords(bool isLeft) const;  // Above what the left side has, or below the right side.
    float middle() const { return inside.getCentreY(); }

    // As in the tube of the delay's pedal, half as loud is more than half as tall. 1 is as tall as there is room.
    float tallest() const;
    float heightOf(float level) const;
    float levelAt(float height) const;
    // For a hand that moves something away from the middle, so far that this level becomes louder.
    double percentAfter(float level, float distance) const;

    void paintSoundItself(juce::Graphics&, float x, SentHistory::Loudness) const; // As a bar.
    void paintMiddle(juce::Graphics&) const;

    static constexpr float widthOfBar = 12;

protected:
    void paintEmpty(juce::Graphics&) const;
    void paintLine(juce::Graphics&, float x, float strength) const; // Upright, from the top to the bottom.
    void paintNamesOfSides(juce::Graphics&) const;
    void paintWordsBelow(juce::Graphics&, const juce::String&, float x) const;
    juce::Rectangle<float> rowBelow() const; // As wide as one of these words may be.

private:
    juce::Rectangle<float> inside;
};

// How strongly something shines while a sound is so loud. Not by the rule of the height, or in a full song all would be
// bright all the time.
float lightOf(float level);

juce::Colour onGround(juce::Colour, float strength);

} // namespace iconsequence::mixer
