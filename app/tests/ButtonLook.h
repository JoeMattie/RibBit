#pragma once

#include "Contrast.h"
#include "controls/ToolButton.h"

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

// The part of a button that can be seen. A finger can hit more than that.
inline juce::Image pictureOf(juce::Button& button)
{
    look::AppLookAndFeel style;
    button.setLookAndFeel(&style);
    const auto* tool = dynamic_cast<const ToolButton*>(&button);
    auto image = button.createComponentSnapshot(tool != nullptr ? tool->drawnBounds() : button.getLocalBounds());
    button.setLookAndFeel(nullptr);
    return image;
}

// How many points of a button have this colour. Edges of a shape are mixed with what is behind them and do not count.
inline int pointsIn(juce::Button& button, juce::Colour colour)
{
    const auto image = pictureOf(button);
    int found = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            found += image.getPixelAt(x, y) == colour ? 1 : 0;
    return found;
}

// How far the strongest colour in a button is from grey, from 0 to 1.
inline float strongestColour(juce::Button& button)
{
    const auto image = pictureOf(button);
    float strongest = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x) {
            const auto pixel = image.getPixelAt(x, y);
            strongest = std::max(strongest, pixel.getSaturation() * pixel.getBrightness());
        }
    return strongest;
}

// The colour in the middle of each side of a button's edge. Black when they are not all the same.
inline juce::Colour edgeOf(juce::Button& button)
{
    const auto image = pictureOf(button);
    const int right = image.getWidth() - 1, bottom = image.getHeight() - 1;
    const auto top = image.getPixelAt(right / 2, 0);
    for (const auto side :
         {image.getPixelAt(right / 2, bottom), image.getPixelAt(0, bottom / 2), image.getPixelAt(right, bottom / 2)})
        if (side != top)
            return juce::Colours::black;
    return top;
}

// The sign and the edge of a button have this colour, and the sign is easy to see. The word and the fill are as on a
// plain button. The fill still shows when somebody points at the button or presses it.
inline void checkSignAndEdge(juce::Button& button, juce::Colour colour, juce::Button& plain)
{
    constexpr double easyToSee = 3.0; // For shapes rather than text.
    constexpr int someOfTheSign = 30;
    CHECK(contrast(colour, look::colour::control) >= easyToSee);
    CHECK(pointsIn(button, colour) > someOfTheSign);
    const auto picture = pictureOf(button);
    CHECK(pointsIn(button, look::colour::control) > picture.getWidth() * picture.getHeight() / 2);
    CHECK(strongestColour(button) > strongestColour(plain) + 0.3f);
    CHECK(edgeOf(plain) == look::colour::outline);
    CHECK(edgeOf(button) == colour);
    for (const auto state : {juce::Button::buttonOver, juce::Button::buttonDown}) {
        button.setState(state);
        CHECK(edgeOf(button) == colour);
        CHECK(pointsIn(button, look::colour::control) == 0);
    }
    button.setState(juce::Button::buttonNormal);
}

} // namespace iconsequence::test
