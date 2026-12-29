#pragma once

#include "PedalPicture.h"
#include "../../grid/RaisedKey.h"

#include <array>
#include <vector>

namespace iconsequence::mixer {

// Points that touch each other, row after row, each with its own light from 0 to 1. Where a pixel of the monitor lies on
// more than one of them, it has their mean, so no seam can be seen between two that are alike.
void drawTouchingPoints(juce::Graphics&, juce::Rectangle<float> area, int columns, const std::vector<float>& lights,
                        juce::Colour, const grid::Pixels&);

// The light on the glass around what this draws, a tight one and a wide one. All of it has to be in the area.
void drawGlowOf(juce::Graphics&, juce::Rectangle<int> area,
                const std::function<void(juce::Graphics&, const grid::Pixels&)>& draw);

// A small screen of points, such as the one of a car stereo, with the pictures for it. What they show makes no
// difference here.
class PointScreen {
public:
    static constexpr int columns = 72, rows = 20;
    using Points = std::array<int, columns * rows>; // From 0 for dark to 3 for bright, row after row.

    // In the file, the pictures stand one under the other. Each pixel is one point in one of four greys. The area is
    // that of all points of a picture, in page units.
    PointScreen(PedalPicture::File png, juce::Rectangle<float> area);

    int count() const { return static_cast<int>(pictures.size()); }
    const Points& picture(int number) const { return pictures[static_cast<size_t>(number)]; }

    void drawPoints(juce::Graphics&, const Points&, juce::Colour, const grid::Pixels&) const;

    // Very fine lines between the points, as the last step. Where a pixel is too large for them there are none,
    // because some would look much darker than others.
    void drawLines(juce::Graphics&, const grid::Pixels&) const;

private:
    juce::Rectangle<float> pointAt(int column, int row) const;

    const juce::Rectangle<float> area;
    std::vector<Points> pictures;
};

} // namespace iconsequence::mixer
