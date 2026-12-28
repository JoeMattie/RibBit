#pragma once

#include <span>
#include <vector>

namespace iconsequence::look {

// How light lies on polished metal.
struct Shine {
    float strength = 1.0f;    // 1 as on a note. 0 leaves everything as it is.
    std::vector<int> pitches; // See Lights.
};

// A value that grows evenly across a surface in one direction, so that its lines are straight.
struct Slope {
    juce::Point<float> zero;    // One place where it is 0.
    juce::Point<float> perUnit; // How much it grows for each unit to the right, and for each unit down.

    float at(juce::Point<float> place) const { return (place - zero).getDotProduct(perUnit); }
};

// From 0 at the upper edge of an area to 1 at the lower one, along the middle. Its lines lean to one side.
Slope downMetal(juce::Rectangle<float> area, float degrees);

// From 0 at the left edge of an area to 1 at the right one, for the lights that lie across metal. They are all a little
// slanted.
Slope acrossMetal(juce::Rectangle<float> area);

// Light and dark by turns along metal. They show the pitches of a chord, in semitones: from left to right each has its
// part, and the higher it is, the closer together the lights are there. They count from the lowest one when that is
// below 0. A single pitch has only a few calm lights.
class Lights {
public:
    explicit Lights(std::span<const int> pitches);

    float at(float across) const; // 1 in the brightest light, and -1 in the darkest reflection.
    bool areCalm() const { return places.size() == 1; }

private:
    // The middle of the part of one pitch.
    struct Place {
        float across, lightsPerWidth;
        float lightsBefore; // From the left edge to here.
    };
    std::vector<Place> places;
};

// Polishes what is in this area already, with light and shadow over its colours. It draws with a few gradients and
// keeps nothing, so whoever draws many of them had better keep the picture.
void drawPolish(juce::Graphics&, juce::Rectangle<float> area, float corner, const Shine& = {});

} // namespace iconsequence::look
