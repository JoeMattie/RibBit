#pragma once

#include "Contrast.h"

#include <doctest/doctest.h>

namespace iconsequence::test {

// How many points of a button are clearly lighter or darker than on a usual one with the same words. A difference in
// colour alone does not count, because not everybody sees it.
inline int pointsUnlikeUsual(juce::TextButton& button)
{
    look::AppLookAndFeel style;
    const auto draw = [&](juce::TextButton& toDraw) {
        toDraw.setLookAndFeel(&style);
        auto image = toDraw.createComponentSnapshot(toDraw.getLocalBounds());
        toDraw.setLookAndFeel(nullptr);
        return image;
    };
    juce::TextButton usual{button.getButtonText()};
    usual.setSize(button.getWidth(), button.getHeight());
    const auto one = draw(button), other = draw(usual);
    int found = 0;
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x) {
            constexpr float clearly = 0.3f;
            const auto difference =
                one.getPixelAt(x, y).getPerceivedBrightness() - other.getPixelAt(x, y).getPerceivedBrightness();
            found += std::abs(difference) > clearly ? 1 : 0;
        }
    return found;
}

// How many points of a button have this colour. Edges of a shape are mixed with what is behind them and do not count.
inline int pointsIn(juce::Button& button, juce::Colour colour)
{
    look::AppLookAndFeel style;
    button.setLookAndFeel(&style);
    const auto image = button.createComponentSnapshot(button.getLocalBounds());
    button.setLookAndFeel(nullptr);
    int found = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            found += image.getPixelAt(x, y) == colour ? 1 : 0;
    return found;
}

// How far the strongest colour in a button is from grey, from 0 to 1.
inline float strongestColour(juce::Button& button)
{
    look::AppLookAndFeel style;
    button.setLookAndFeel(&style);
    const auto image = button.createComponentSnapshot(button.getLocalBounds());
    button.setLookAndFeel(nullptr);
    float strongest = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x) {
            const auto pixel = image.getPixelAt(x, y);
            strongest = std::max(strongest, pixel.getSaturation() * pixel.getBrightness());
        }
    return strongest;
}

// The sign of a button has this colour and is easy to see. The word and the fill are as on a plain button.
inline void checkSign(juce::Button& button, juce::Colour colour, juce::Button& plain)
{
    constexpr double easyToSee = 3.0; // For shapes rather than text.
    constexpr int someOfTheSign = 30;
    CHECK(contrast(colour, look::colour::control) >= easyToSee);
    CHECK(pointsIn(button, colour) > someOfTheSign);
    CHECK(pointsIn(button, look::colour::control) > button.getWidth() * button.getHeight() / 2);
    CHECK(strongestColour(button) > strongestColour(plain) + 0.3f);
}

} // namespace iconsequence::test
