#pragma once

#include <span>
#include <vector>

namespace iconsequence::look {

// A value that grows evenly across a surface in one direction, so that its lines are straight.
struct Slope {
    juce::Point<float> zero;    // One place where it is 0.
    juce::Point<float> perUnit; // How much it grows for each unit to the right, and for each unit down.

    float at(juce::Point<float> place) const { return (place - zero).getDotProduct(perUnit); }
};

// From 0 at the upper edge of an area to 1 at the lower one, along the middle. Its lines lean to one side.
Slope downMetal(juce::Rectangle<float> area, float degrees);

// The lights that lie across metal, all a little slanted. At 1 there is the brightest light, and at -1 the darkest
// reflection.
Slope acrossMetal(juce::Rectangle<float> area);
float lightAt(float across, float lightsInWidth = 1.5f);

// Lights that show the pitches of a chord, in semitones: from left to right each has its part, and the higher it is,
// the closer together the lights are there. They count from the lowest pitch when that is below 0. A single pitch has
// the few calm lights of lightAt().
class Lights {
public:
    explicit Lights(std::span<const int> pitches);

    float at(float across) const;
    bool areCalm() const { return places.size() == 1; }

private:
    // The middle of the part of one pitch.
    struct Place {
        float across, lightsPerWidth;
        float lightsBefore; // From the left edge to here.
    };
    std::vector<Place> places;
};

} // namespace iconsequence::look
