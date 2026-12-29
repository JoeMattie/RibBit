#include "TwoSidedPlot.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr float leftOfGround = 34, belowGround = 17; // For the words at the left and below.
constexpr float besideTallest = 17;              // For the words above and below what is in the picture.
} // namespace

TwoSidedPlot::TwoSidedPlot(juce::Rectangle<int> bounds)
    : inside(bounds.toFloat().withTrimmedLeft(leftOfGround).withTrimmedBottom(belowGround))
{
}

juce::Rectangle<float> TwoSidedPlot::rowOfWords(bool isLeft) const
{
    auto rest = inside;
    return isLeft ? rest.removeFromTop(besideTallest) : rest.removeFromBottom(besideTallest);
}

float TwoSidedPlot::tallest() const
{
    return inside.getHeight() / 2 - besideTallest;
}

float TwoSidedPlot::heightOf(float level) const
{
    return tallest() * std::sqrt(std::min(1.0f, level));
}

float TwoSidedPlot::levelAt(float height) const
{
    const auto share = juce::jlimit(0.0f, 1.0f, height / tallest());
    return share * share;
}

double TwoSidedPlot::percentAfter(float level, float distance) const
{
    return 100 * static_cast<double>(levelAt(heightOf(level) + distance));
}

void TwoSidedPlot::paintEmpty(juce::Graphics& g) const
{
    g.fillAll(look::colour::panel);
    g.setColour(look::fixed::meterGround);
    g.fillRect(inside);
}

void TwoSidedPlot::paintLine(juce::Graphics& g, float x, float strength) const
{
    g.setColour(look::fixed::meterMark.withAlpha(strength));
    g.fillRect(inside.withWidth(1).withX(x - 0.5f));
}

void TwoSidedPlot::paintMiddle(juce::Graphics& g) const
{
    g.setColour(look::fixed::meterMark.withAlpha(0.43f));
    g.fillRect(inside.withHeight(1).withY(middle() - 0.5f));
}

void TwoSidedPlot::paintNamesOfSides(juce::Graphics& g) const
{
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    const juce::Rectangle<float> beside{0, 0, inside.getX() - 5, 16};
    g.drawText("Left", beside.withY(middle() - tallest() / 2 - 8), juce::Justification::centredRight, false);
    g.drawText("Right", beside.withY(middle() + tallest() / 2 - 8), juce::Justification::centredRight, false);
}

juce::Rectangle<float> TwoSidedPlot::rowBelow() const
{
    return {0, inside.getBottom(), 64, belowGround};
}

void TwoSidedPlot::paintWordsBelow(juce::Graphics& g, const juce::String& words, float x) const
{
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    g.drawText(words, rowBelow().withCentre({x, rowBelow().getCentreY()}), juce::Justification::centred, false);
}

void TwoSidedPlot::paintSoundItself(juce::Graphics& g, float x, SentHistory::Loudness now) const
{
    const auto light = lightOf(std::max(now.left, now.right));
    const juce::Rectangle<float> bar{widthOfBar, 2 * tallest()};
    g.setColour(onGround(look::fixed::meterMark, 0.58f + 0.36f * light));
    g.fillRoundedRectangle(bar.withCentre({x, middle()}), widthOfBar / 2);
}

float lightOf(float level)
{
    constexpr float brightest = 0.8f; // A louder sound gives no more light.
    return std::min(1.0f, level / brightest);
}

juce::Colour onGround(juce::Colour colour, float strength)
{
    return look::fixed::meterGround.interpolatedWith(colour, strength);
}

} // namespace iconsequence::mixer
