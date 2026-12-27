#pragma once

namespace iconsequence {

// Where a square picture stays sharp while a component paints itself: on whole pixels of the screen, as many of them as
// fit into this area. It can lie up to half a pixel beside it.
class SharpSquare {
public:
    SharpSquare(const juce::Component&, const juce::Graphics&, juce::Rectangle<int> area);

    // One that was made for another size is scaled, until the right one is there.
    void draw(juce::Graphics&, const juce::Image&) const;

    int side = 0;           // In pixels
    float pixelsInUnit = 1; // Of the page

private:
    juce::Point<float> corner; // From that of the component, in units
};

} // namespace iconsequence
