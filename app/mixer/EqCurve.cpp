#include "EqCurve.h"
#include "EqSettings.h"
#include "synth/mix/EqDesign.h"

#include <cmath>
#include <numeric>

namespace iconsequence::mixer {

namespace {
constexpr float besidePlot = 34.0f; // For the decibels at the left.
constexpr float underPlot = 17.0f;  // For the frequencies.
constexpr float betweenColumns = 2.0f;
constexpr double mostDecibels = 18; // At the top, and as much below 0 at the bottom.
constexpr double tenfolds = 3;      // From 20 Hz to 20 kHz.
constexpr float numberRadius = 10.0f;

// For people who do not see it.
juce::String inWords(const Eq& eq)
{
    juce::StringArray bands;
    for (const auto& band : eq.bands) {
        const auto gain = band.type == EqBand::Type::pass ? juce::String{} : " " + gainText(band.gain);
        bands.add("Band " + juce::String(bands.size() + 1) + " " + nameOf(band.type) + " " +
                  hertzText(band.frequency.value()) + gain);
    }
    return bands.joinIntoString(", ");
}
} // namespace

void drawBandNumber(juce::Graphics& g, int band, juce::Point<float> middle, bool isChosen)
{
    const auto circle = juce::Rectangle<float>{2 * numberRadius, 2 * numberRadius}.withCentre(middle);
    g.setColour(isChosen ? look::colour::active : look::colour::panel);
    g.fillEllipse(circle);
    g.setColour(look::colour::text);
    g.drawEllipse(circle.reduced(0.75f), look::size::outline);
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::text);
    g.setFont(look::font::label().boldened());
    g.drawText(juce::String(band + 1), circle, juce::Justification::centred, false);
}

EqCurve::EqCurve()
{
    setTitle("Curve of the EQ");
    setDescription(inWords(shown));
    setOpaque(true);
}

void EqCurve::show(const Eq& eq)
{
    if (std::exchange(shown, eq) == eq)
        return;
    setDescription(inWords(eq));
    workOut();
    repaint();
}

void EqCurve::choose(int band)
{
    if (std::exchange(chosen, band) != band)
        repaint();
}

void EqCurve::setSampleRate(double rate)
{
    if (juce::exactlyEqual(std::exchange(sampleRate, rate), rate))
        return;
    workOut();
    repaint();
}

juce::Rectangle<float> EqCurve::plot() const
{
    return getLocalBounds().toFloat().withTrimmedLeft(besidePlot).withTrimmedBottom(underPlot);
}

float EqCurve::xOf(double hertz) const
{
    const auto area = plot();
    return area.getX() + area.getWidth() * static_cast<float>(std::log10(hertz / EqFrequency::lowest) / tenfolds);
}

float EqCurve::yOf(double decibels) const
{
    const auto area = plot();
    return area.getCentreY() - area.getHeight() / 2 * static_cast<float>(decibels / mostDecibels);
}

// At its frequency, a pass is as loud as its Q says.
juce::Point<float> EqCurve::pointOf(int number) const
{
    const auto& band = shown.bands[static_cast<size_t>(number)];
    const double decibels =
        band.type == EqBand::Type::pass ? 20 * std::log10(band.q.value() / 10.0) : band.gain.value() / 2.0;
    return placeOf(band.frequency.value(), decibels);
}

void EqCurve::workOut()
{
    columns.clear();
    const auto filters = designEq(asHeard(shown), sampleRate);
    const double highest = 0.499 * sampleRate; // Nothing above half of it can sound, so the curve ends there.
    const auto width = plot().getWidth();
    for (float x = 0; x < width + betweenColumns; x += betweenColumns) {
        const double hertz = EqFrequency::lowest * std::pow(10.0, tenfolds * x / width);
        if (hertz > highest)
            break;
        auto& gains = columns.emplace_back();
        std::transform(filters.begin(), filters.end(), gains.begin(),
                       [&](const EqCoefficients& band) { return static_cast<float>(gainAt(band, hertz, sampleRate)); });
    }
}

void EqCurve::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::panel);
    g.setColour(look::colour::page);
    g.fillRect(plot());
    paintScale(g);
    paintCurves(g);
    for (int band = 0; band < Eq::bandCount; ++band)
        if (band != chosen)
            paintPoint(g, band);
    paintPoint(g, chosen); // Over the others.
}

void EqCurve::paintScale(juce::Graphics& g) const
{
    const auto area = plot();
    const auto upright = [&](double hertz) { g.fillRect(xOf(hertz), area.getY(), 1.0f, area.getHeight()); };
    const auto level = [&](double decibels) { g.fillRect(area.getX(), yOf(decibels), area.getWidth(), 1.0f); };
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
        g.drawText(text, juce::Rectangle<float>{0, y - 8, area.getX() - 5, 16}, juce::Justification::centredRight,
                   false);
    };
    for (const int decibels : {-12, -6, 6, 12})
        beside(gainText(EqGain{2 * decibels}).upToFirstOccurrenceOf(".", false, false), yOf(decibels));
    beside("0 dB", yOf(0));
    for (const int hertz : {30, 50, 100, 200, 500, 1000, 2000, 5000, 10000}) {
        const auto place =
            juce::Rectangle<float>{60, underPlot}.withCentre({xOf(hertz), area.getBottom() + underPlot / 2});
        g.drawText(hertzText(hertz), place, juce::Justification::centred, false);
    }
}

void EqCurve::paintCurves(juce::Graphics& g) const
{
    const auto area = plot();
    const auto lineOf = [&](const std::function<float(const Gains&)>& decibelsOf) {
        const auto heightOf = [&](const Gains& gains) {
            return juce::jlimit(area.getY() - 4, area.getBottom() + 4, yOf(decibelsOf(gains)));
        };
        juce::Path line;
        line.startNewSubPath(area.getX(), heightOf(columns.front()));
        for (size_t column = 1; column < columns.size(); ++column)
            line.lineTo(area.getX() + static_cast<float>(column) * betweenColumns, heightOf(columns[column]));
        return line;
    };
    const juce::Graphics::ScopedSaveState beforeClip{g};
    g.reduceClipRegion(area.toNearestInt());
    const auto colour = shown.isOn ? look::colour::active : look::colour::outline;
    auto alone = lineOf([this](const Gains& gains) { return gains[static_cast<size_t>(chosen)]; });
    alone.lineTo(alone.getCurrentPosition().x, yOf(0));
    alone.lineTo(area.getX(), yOf(0));
    alone.closeSubPath();
    g.setColour(colour.withMultipliedAlpha(0.2f));
    g.fillPath(alone);
    g.setColour(colour);
    g.strokePath(lineOf([](const Gains& gains) { return std::accumulate(gains.begin(), gains.end(), 0.0f); }),
                 juce::PathStrokeType{2.5f});
}

void EqCurve::paintPoint(juce::Graphics& g, int band) const
{
    const auto middle = plot().reduced(numberRadius).getConstrainedPoint(pointOf(band));
    if (band == chosen) {
        g.setColour(look::colour::text.withMultipliedAlpha(0.6f));
        g.drawEllipse(juce::Rectangle<float>{28, 28}.withCentre(middle), look::size::outline);
    }
    drawBandNumber(g, band, middle, band == chosen);
}

std::unique_ptr<juce::AccessibilityHandler> EqCurve::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

} // namespace iconsequence::mixer
