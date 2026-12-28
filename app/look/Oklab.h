#pragma once

#include <array>
#include <cmath>

// Colours as the eye compares them. Between two of them lies the colour one expects there, and not a grey one as with
// red, green and blue. The numbers are from OKLab (Ottosson, 2020).
namespace iconsequence::look {

struct Oklab {
    double lightness = 0.0;  // From 0 for black to 1 for white.
    double a = 0.0, b = 0.0; // Away from grey: towards red or green, and towards yellow or blue.
};

// Red, green and blue without the curve of the screen, which can show 0 to 1.
using Light = std::array<double, 3>;

inline Light lightOf(juce::Colour colour)
{
    const auto linear = [](float channel) {
        return channel <= 0.04045f ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
    };
    return {linear(colour.getFloatRed()), linear(colour.getFloatGreen()), linear(colour.getFloatBlue())};
}

// CIE L*, from 0 for black to 100 for white.
inline double cieLightness(juce::Colour colour)
{
    const auto [red, green, blue] = lightOf(colour);
    const auto luminance = 0.2126 * red + 0.7152 * green + 0.0722 * blue;
    constexpr double nearlyBlack = 216.0 / 24389.0;
    return luminance > nearlyBlack ? 116 * std::cbrt(luminance) - 16 : luminance * 24389.0 / 27.0;
}

inline Light lightOf(const Oklab& colour)
{
    const auto cube = [](double value) { return value * value * value; };
    const auto l = cube(colour.lightness + 0.3963377774 * colour.a + 0.2158037573 * colour.b);
    const auto m = cube(colour.lightness - 0.1055613458 * colour.a - 0.0638541728 * colour.b);
    const auto s = cube(colour.lightness - 0.0894841775 * colour.a - 1.2914855480 * colour.b);
    return {4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
            -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
            -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s};
}

inline Oklab oklabOf(const Light& light)
{
    const auto [red, green, blue] = light;
    const auto l = std::cbrt(0.4122214708 * red + 0.5363325363 * green + 0.0514459929 * blue);
    const auto m = std::cbrt(0.2119034982 * red + 0.6806995451 * green + 0.1073969566 * blue);
    const auto s = std::cbrt(0.0883024619 * red + 0.2817188376 * green + 0.6299787005 * blue);
    return {.lightness = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
            .a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            .b = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s};
}

inline Oklab oklabOf(juce::Colour colour) { return oklabOf(lightOf(colour)); }

// The nearest colour that the screen can show.
inline juce::Colour onScreen(const Light& light)
{
    const auto channel = [](double share) {
        const auto curved = share <= 0.0031308 ? 12.92 * share : 1.055 * std::pow(share, 1 / 2.4) - 0.055;
        return static_cast<juce::uint8>(juce::roundToInt(255 * juce::jlimit(0.0, 1.0, curved)));
    };
    return {channel(light[0]), channel(light[1]), channel(light[2])};
}

} // namespace iconsequence::look
