#include "TonePlot.h"
#include "EqSettings.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr float besidePlot = 34.0f; // For the decibels at the left.
constexpr float underPlot = 17.0f;  // For the frequencies.
constexpr double tenfolds = 3;      // From the lowest tone at the left to the highest.
constexpr double mostDecibels = 18; // At the top, and as much below 0 at the bottom.
constexpr float loudestTone = 0;    // At the top, in decibels. What is heard has a scale of its own.
static_assert(HeardTones::highestHertz == 1000 * HeardTones::lowestHertz);
} // namespace

TonePlot::TonePlot(juce::Rectangle<int> bounds)
    : inside(bounds.toFloat().withTrimmedLeft(besidePlot).withTrimmedBottom(underPlot))
{
}

TonePlot TonePlot::withoutNumbers(juce::Rectangle<float> area)
{
    TonePlot plot{juce::Rectangle<int>{}};
    plot.inside = area;
    return plot;
}

float TonePlot::xOf(double hertz) const
{
    return inside.getX() +
           inside.getWidth() * static_cast<float>(std::log10(hertz / HeardTones::lowestHertz) / tenfolds);
}

float TonePlot::yOf(double decibels) const
{
    return inside.getCentreY() - inside.getHeight() / 2 * static_cast<float>(decibels / mostDecibels);
}

double TonePlot::timesHigher(float right) const
{
    return std::pow(10.0, tenfolds * right / inside.getWidth());
}

double TonePlot::decibelsLouder(float up) const
{
    return up * mostDecibels / (inside.getHeight() / 2);
}

void TonePlot::paint(juce::Graphics& g, const HeardTones::Levels& levels) const
{
    g.fillAll(look::colour::panel);
    g.setColour(look::colour::page);
    g.fillRect(inside);
    paintTones(g, levels);
    paintScale(g);
}

void TonePlot::paintTones(juce::Graphics& g, const HeardTones::Levels& levels) const
{
    const auto under = inside.getBottom() + 1; // So that silence leaves no line.
    const float columnWidth = inside.getWidth() / HeardTones::columnCount;
    const auto heightOf = [&](float level) {
        return under - inside.getHeight() * (level - HeardTones::bottom) / (loudestTone - HeardTones::bottom);
    };
    juce::Path tones;
    tones.startNewSubPath(inside.getX(), heightOf(levels.front()));
    for (size_t column = 0; column < levels.size(); ++column)
        tones.lineTo(inside.getX() + (static_cast<float>(column) + 0.5f) * columnWidth, heightOf(levels[column]));
    tones.lineTo(inside.getRight(), heightOf(levels.back()));

    const juce::Graphics::ScopedSaveState beforeClip{g};
    g.reduceClipRegion(inside.toNearestInt());
    g.setColour(look::colour::outline.withMultipliedAlpha(0.7f));
    g.strokePath(tones, juce::PathStrokeType{1.0f});
    tones.lineTo(inside.getRight(), under);
    tones.lineTo(inside.getX(), under);
    tones.closeSubPath();
    g.setColour(look::colour::outline.withMultipliedAlpha(0.35f));
    g.fillPath(tones);
}

void TonePlot::paintScale(juce::Graphics& g) const
{
    const auto upright = [&](double hertz) { g.fillRect(xOf(hertz), inside.getY(), 1.0f, inside.getHeight()); };
    const auto level = [&](double decibels) { g.fillRect(inside.getX(), yOf(decibels), inside.getWidth(), 1.0f); };
    g.setColour(look::colour::divider.withMultipliedAlpha(0.5f));
    for (const int unit : {10, 100, 1000})
        for (int times = unit == 10 ? 3 : 2; times <= 9; ++times)
            upright(unit * times);
    for (const int decibels : {-12, -6, 6, 12})
        level(decibels);
    g.setColour(look::colour::divider);
    for (const int hertz : {100, 1000, 10000})
        upright(hertz);
    g.setColour(look::colour::outline);
    level(0);

    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    const auto beside = [&](const juce::String& text, float y) {
        g.drawText(text, juce::Rectangle<float>{0, y - 8, inside.getX() - 5, 16}, juce::Justification::centredRight,
                   false);
    };
    for (const int decibels : {-12, -6, 6, 12})
        beside(gainText(EqGain{2 * decibels}).upToFirstOccurrenceOf(".", false, false), yOf(decibels));
    beside("0 dB", yOf(0));
    for (const int hertz : {30, 50, 100, 200, 500, 1000, 2000, 5000, 10000}) {
        const auto place =
            juce::Rectangle<float>{60, underPlot}.withCentre({xOf(hertz), inside.getBottom() + underPlot / 2});
        g.drawText(hertzText(hertz), place, juce::Justification::centred, false);
    }
}

} // namespace iconsequence::mixer
