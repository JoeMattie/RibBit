#pragma once

#include "PedalPicture.h"
#include "../../grid/RaisedKey.h"

namespace iconsequence::mixer {

// A small screen of points, such as the one of a car stereo, with the pictures for it. What they show makes no
// difference here.
class PointScreen {
public:
    static constexpr int columns = 72, rows = 20;

    // In the file, the pictures stand one under the other. Each pixel is one point in one of four greys. The area is
    // that of all points of a picture, in page units.
    PointScreen(PedalPicture::File png, juce::Rectangle<float> area);

    int count() const { return static_cast<int>(greys.size()) / (columns * rows); }

    // The points touch each other. Where a pixel of the monitor lies on more than one of them, it has their mean, so
    // no seam can be seen between two that are alike.
    void drawPoints(juce::Graphics&, int picture, juce::Colour, const grid::Pixels&) const;

    // Very fine lines between the points, as the last step. Where a pixel is too large for them there are none,
    // because some would look much darker than others.
    void drawLines(juce::Graphics&, const grid::Pixels&) const;

private:
    juce::Rectangle<float> pointAt(int column, int row) const;

    const juce::Rectangle<float> area;
    std::vector<int> greys; // From 0 to 3.
};

} // namespace iconsequence::mixer
