#pragma once

#include "app.h"

#include <cstdlib>

namespace iconsequence::test {

// Edges are drawn a little differently on Windows.
inline bool isNearPurple(juce::Colour drawn)
{
    const juce::Colour purple = look::colour::automation;
    constexpr int mostApart = 40; // Of 255.
    return 255 - drawn.getAlpha() <= mostApart && std::abs(drawn.getRed() - purple.getRed()) <= mostApart &&
           std::abs(drawn.getGreen() - purple.getGreen()) <= mostApart &&
           std::abs(drawn.getBlue() - purple.getBlue()) <= mostApart;
}

// Whether something in this place has the edge of what an automation note changes, on most of the left and of the right
// side. The round corners do not count.
inline bool isPurpleAt(juce::Component& owner, juce::Rectangle<int> place)
{
    const auto image = owner.createComponentSnapshot(place, false);
    const int top = image.getHeight() / 4, bottom = image.getHeight() - top;
    constexpr int widthOfSide = 5;
    const auto isSidePurple = [&](int left) {
        int found = 0;
        for (int y = top; y < bottom; ++y) {
            bool isFound = false;
            for (int x = left; x < left + widthOfSide; ++x)
                isFound = isFound || isNearPurple(image.getPixelAt(x, y));
            found += isFound ? 1 : 0;
        }
        return found > (bottom - top) / 2;
    };
    return isSidePurple(0) && isSidePurple(image.getWidth() - widthOfSide);
}

inline bool isPurple(juce::Component& control)
{
    return isPurpleAt(control, control.getLocalBounds());
}

} // namespace iconsequence::test
