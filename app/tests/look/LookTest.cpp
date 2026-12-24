#include "app.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {
// The contrast ratio defined by the WCAG 2 accessibility guidelines, from 1 to 21.
double luminance(juce::Colour colour)
{
    const auto linear = [](float channel) {
        return channel <= 0.04045f ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(colour.getFloatRed()) + 0.7152 * linear(colour.getFloatGreen()) +
           0.0722 * linear(colour.getFloatBlue());
}

double contrast(juce::Colour a, juce::Colour b)
{
    const auto [darker, lighter] = std::minmax({luminance(a), luminance(b)});
    return (lighter + 0.05) / (darker + 0.05);
}

constexpr double easyToRead = 7.0;
constexpr double easyToSee = 3.0; // For edges and shapes rather than text
} // namespace

TEST_CASE("text is easy to read on every surface")
{
    using namespace look::colour;

    for (const auto surface : {page, panel, control}) {
        CHECK(contrast(text, surface) >= easyToRead);
        CHECK(contrast(textQuiet, surface) >= easyToRead);
        CHECK(contrast(warning, surface) >= easyToRead);
    }
    CHECK(contrast(textOnActive, active) >= easyToRead);
}

TEST_CASE("controls stand out from the panel behind them")
{
    using namespace look::colour;
    CHECK(contrast(outline, panel) >= easyToSee);
    CHECK(contrast(outline, control) >= easyToSee);
    CHECK(contrast(active, control) >= easyToSee);
}

TEST_CASE("every instrument colour carries readable text and stands out from the grid")
{
    for (int number = 1; number <= look::numInstrumentColours; ++number) {
        CAPTURE(number);
        CHECK(contrast(look::textOnInstrument, look::instrumentColour(number)) >= easyToRead);
        CHECK(contrast(look::instrumentColour(number), look::colour::panel) >= easyToSee);
    }
}

TEST_CASE("instrument colours repeat after the last one")
{
    CHECK(look::instrumentColour(1) == look::instrumentColour(1 + look::numInstrumentColours));
    CHECK(look::instrumentColour(1) != look::instrumentColour(2));
}
