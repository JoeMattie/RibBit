#pragma once

namespace iconsequence::look {

// How light lies on polished metal.
struct Shine {
    float strength = 1.0f; // 1 as on a note. 0 leaves everything as it is.
};

// A value that grows evenly across a surface in one direction, so that its lines are straight.
struct Slope {
    juce::Point<float> zero;    // One place where it is 0.
    juce::Point<float> perUnit; // How much it grows for each unit to the right, and for each unit down.

    float at(juce::Point<float> place) const { return (place - zero).getDotProduct(perUnit); }
};

// From 0 at the upper edge of an area to 1 at the lower one, along the middle. Its lines lean to one side.
Slope downMetal(juce::Rectangle<float> area, float degrees);

// The lights that lie across metal, all a little slanted. At 1 there is the brightest light, and at -1 the darkest
// reflection. The key of a note and its face have them in common.
Slope acrossMetal(juce::Rectangle<float> area);
float lightAt(float across);

// Polishes what is in this area already, with light and shadow over its colours. It draws with a few gradients and
// keeps nothing, so whoever draws many of them had better keep the picture.
void drawPolish(juce::Graphics&, juce::Rectangle<float> area, float corner, const Shine& = {});

// The same on a face of one colour.
void drawPolishedFace(juce::Graphics&, juce::Rectangle<float> area, float corner, juce::Colour, const Shine& = {});

} // namespace iconsequence::look
