#include "LevelBlocks.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr float usualCount = 48.0f;
constexpr int leastStep = 3;          // In pixels, with the gap. With fewer, a gap is as high as a block.
constexpr float shareWhenOff = 0.13f; // Of its colour, on the dark ground.

// By their height. On the scale of a fader, that is about -12, -5 and -1 dB.
constexpr float lastGreen = 0.52f, allYellow = 0.76f, firstRed = 0.93f;

// A half always goes up. juce::roundToInt goes to the even number.
int nearest(float number)
{
    return static_cast<int>(std::floor(number + 0.5f));
}
} // namespace

LevelBlocks::LevelBlocks(juce::Rectangle<float> area, const grid::Pixels& pixelsToUse) : pixels(pixelsToUse)
{
    // Only whole pixels inside count. Rounding may have moved an edge by a hair.
    const auto inside = (area * pixels.perUnit + pixels.origin).expanded(0.01f).getLargestIntegerWithin();
    step = juce::jmax(leastStep, nearest(static_cast<float>(inside.getHeight()) / usualCount));
    gap = nearest(static_cast<float>(step) / 3);
    const int spaceForSteps = inside.getHeight() + gap; // There is no gap over the highest block.
    number = spaceForSteps / step;
    left = inside.getX();
    right = inside.getRight();
    bottom = inside.getBottom() - (spaceForSteps - number * step) / 2;
}

int LevelBlocks::litAt(float level) const
{
    if (level <= 0)
        return 0;
    return juce::jlimit(1, number, nearest(std::sqrt(level) * static_cast<float>(number)));
}

juce::Colour LevelBlocks::colourOf(int index, bool isLit) const
{
    using namespace look::fixed;
    const float height = (static_cast<float>(index) + 0.5f) / static_cast<float>(number);
    const auto toYellow = juce::jlimit(0.0f, 1.0f, (height - lastGreen) / (allYellow - lastGreen));
    const auto toRed = juce::jlimit(0.0f, 1.0f, (height - allYellow) / (firstRed - allYellow));
    const auto lit = levelLow.interpolatedWith(levelHigh, toYellow).interpolatedWith(levelFull, toRed);
    return isLit ? lit : meterGround.interpolatedWith(lit, shareWhenOff);
}

juce::Rectangle<float> LevelBlocks::block(int index) const
{
    const int height = step - gap;
    return inUnits(bottom - index * step - height, height);
}

juce::Rectangle<float> LevelBlocks::gapNearestTo(double position) const
{
    const int blocksBelow = nearest(static_cast<float>(position) * static_cast<float>(number));
    return inUnits(bottom - blocksBelow * step, gap);
}

juce::Rectangle<float> LevelBlocks::lineAt(double position, float thickness) const
{
    const int inPixels = juce::jmax(1, nearest(thickness * pixels.perUnit));
    const auto middle = bottom - position * (number * step - gap);
    return inUnits(juce::roundToInt(middle - inPixels / 2.0), inPixels);
}

float LevelBlocks::atWholePixel(float x) const
{
    return (static_cast<float>(nearest(x * pixels.perUnit + pixels.origin.x)) - pixels.origin.x) / pixels.perUnit;
}

juce::Rectangle<float> LevelBlocks::inUnits(int top, int height) const
{
    return (juce::Rectangle{left, top, right - left, height}.toFloat() - pixels.origin) / pixels.perUnit;
}

} // namespace iconsequence::mixer
