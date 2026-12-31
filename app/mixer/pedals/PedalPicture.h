#pragma once

#include "../../app.h"

namespace iconsequence::mixer {

// A picture that belongs to a pedal, with 4 pixels for each page unit. It is read when it is drawn for the first time.
//
// It keeps itself at half and at a quarter of the size too. A picture that shrinks to less than half while it is drawn
// leaves pixels out, so that thin bright edges flicker.
class PedalPicture {
public:
    static constexpr int pixelsPerUnit = 4;

    struct File {
        const char* data;
        int size;
    };

    // The point is the spot of the picture that lies where it is drawn, in page units from its corner.
    explicit PedalPicture(File png, juce::Point<float> point = {});
    // A JPEG takes far less room, but knows no edges that can be seen through. The mask has them.
    PedalPicture(File jpeg, File mask);

    // The slot is painted into the body. Below the sliders the join can fall between different controls.
    void omitColumn(int x, int width, int below = 0, int lowerX = 0);

    void draw(juce::Graphics&, juce::Point<float> where, float opacity = 1) const;

private:
    const juce::Image& sizeFor(float pixelsForUnit) const;

    struct Cut {
        int x, width, below, lowerX;
    };
    std::optional<Cut> cut;
    File colours, mask{};
    juce::Point<float> point;
    mutable std::vector<juce::Image> sizes; // Each half as large as the one before.
};

// Half as wide and half as high. Each pixel is the mean of four.
juce::Image halfOf(const juce::Image&);

} // namespace iconsequence::mixer
