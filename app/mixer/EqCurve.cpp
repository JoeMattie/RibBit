#include "EqCurve.h"
#include "EqSettings.h"
#include "pedals/BoardEq.h"
#include "synth/mix/EqDesign.h"

#include <cmath>
#include <numeric>

namespace iconsequence::mixer {

namespace {
constexpr float betweenColumns = 2.0f;
constexpr float faintPoint = 0.45f; // The point of a band that is off, so that a person can find it again.

// The number of a band in a circle.
void drawBandNumber(juce::Graphics& g, int band, juce::Point<float> middle, bool isChosen)
{
    point::drawCircle(g, middle, isChosen ? look::colour::active : look::colour::panel);
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::text);
    g.setFont(look::font::label().boldened());
    const auto circle = juce::Rectangle<float>{2 * point::radius, 2 * point::radius}.withCentre(middle);
    g.drawText(juce::String(band + 1), circle, juce::Justification::centred, false);
}

void drawPartBadge(juce::Graphics& g, EqBand::Part part, juce::Point<float> middle, bool isChosen)
{
    if (part == EqBand::Part::stereo)
        return;
    constexpr float badgeRadius = 6.0f;
    const auto centre = middle.translated(point::radius * 0.8f, -point::radius * 0.8f);
    const auto circle = juce::Rectangle<float>{2 * badgeRadius, 2 * badgeRadius}.withCentre(centre);
    g.setColour(isChosen ? look::colour::active : look::colour::panel);
    g.fillEllipse(circle);
    g.setColour(look::colour::text);
    g.drawEllipse(circle.reduced(0.5f), 1.0f);
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::text);
    g.setFont(look::font::label().withHeight(9.0f).boldened());
    g.drawText(part == EqBand::Part::middle ? "M" : "S", circle, juce::Justification::centred, false);
}
} // namespace

EqCurve::EqCurve()
{
    setTitle("Curve of the EQ");
    setDescription(inWords());
    setOpaque(true);
}

// For people who do not see it.
juce::String EqCurve::inWords() const
{
    juce::StringArray bands;
    for (const auto& band : eq().bands) {
        const int number = bands.size();
        const auto gain = hasGain(band.type) ? " " + gainText(band.gain) : juce::String{};
        const auto part = band.part == EqBand::Part::middle  ? juce::String{" Middle"}
                          : band.part == EqBand::Part::sides ? juce::String{" Sides"}
                                                             : juce::String{};
        bands.add(titleOf(number) + " " + textOf(band.type) + " " + hertzText(band.frequency.value()) + gain + part +
                  (isInNote(number) ? " changed by the note" : ""));
    }
    return bands.joinIntoString(", ");
}

void EqCurve::settingsHaveChanged()
{
    setDescription(inWords());
    workOut();
    repaint();
}

void EqCurve::showTones(const HeardTones::Levels& levels)
{
    tones = levels;
    repaint(plot().area().getSmallestIntegerContainer());
}

void EqCurve::showReaction(const EqBandReactions& now)
{
    EqBandReactions seen{};
    constexpr float steps = 128;
    for (size_t band = 0; band < seen.size(); ++band)
        seen[band] = std::round(now[band] * steps) / steps;
    if (std::exchange(reactions, seen) == seen || !hasReactingBand(eq()))
        return;
    workOut();
    repaint(plot().area().getSmallestIntegerContainer());
}

void EqCurve::setSampleRate(double rate)
{
    if (juce::exactlyEqual(std::exchange(sampleRate, rate), rate))
        return;
    workOut();
    repaint();
}

void EqCurve::workOut()
{
    columns.clear();
    targetColumns.clear();
    const bool isReacting = hasReactingBand(eq());
    const EqResponse response{isReacting ? reactingHeard(eq(), reactions) : asHeard(eq()), sampleRate};
    const std::optional<EqResponse> target = isReacting ? std::optional<EqResponse>{std::in_place, asHeard(eq()), sampleRate}
                                                        : std::nullopt;
    const double highest = 0.499 * sampleRate; // Nothing above half of it can sound, so the curve ends there.
    const auto ground = plot();
    for (float x = 0; x < ground.area().getWidth() + betweenColumns; x += betweenColumns) {
        const double hertz = EqFrequency::lowest * ground.timesHigher(x);
        if (hertz > highest)
            break;
        auto& gains = columns.emplace_back();
        for (size_t band = 0; band < gains.size(); ++band)
            gains[band] = static_cast<float>(response.gainAt(band, hertz));
        if (target) {
            auto& targetGains = targetColumns.emplace_back();
            for (size_t band = 0; band < targetGains.size(); ++band)
                targetGains[band] = static_cast<float>(target->gainAt(band, hertz));
        }
    }
}

void EqCurve::paint(juce::Graphics& g)
{
    plot().paint(g, tones);
    paintCurves(g);
    for (int band = 0; band < Eq::bandCount; ++band)
        if (band != chosenBand())
            paintPoint(g, band);
    paintPoint(g, chosenBand()); // Over the others.
}

void EqCurve::paintCurves(juce::Graphics& g) const
{
    const auto ground = plot();
    const auto area = ground.area();
    const auto lineOf = [&](const std::vector<Gains>& source, const std::function<float(const Gains&)>& decibelsOf) {
        const auto heightOf = [&](const Gains& gains) {
            return juce::jlimit(area.getY() - 4, area.getBottom() + 4, ground.yOf(decibelsOf(gains)));
        };
        juce::Path line;
        line.startNewSubPath(area.getX(), heightOf(source.front()));
        for (size_t column = 1; column < source.size(); ++column)
            line.lineTo(area.getX() + static_cast<float>(column) * betweenColumns, heightOf(source[column]));
        return line;
    };
    const juce::Graphics::ScopedSaveState beforeClip{g};
    g.reduceClipRegion(area.toNearestInt());
    const auto colour = eq().isOn ? look::colour::active : look::colour::outline;
    const auto sumGains = [](const Gains& gains) { return std::accumulate(gains.begin(), gains.end(), 0.0f); };
    auto alone = lineOf(columns, [this](const Gains& gains) { return gains[static_cast<size_t>(chosenBand())]; });
    alone.lineTo(alone.getCurrentPosition().x, ground.yOf(0));
    alone.lineTo(area.getX(), ground.yOf(0));
    alone.closeSubPath();
    g.setColour(colour.withMultipliedAlpha(0.2f));
    g.fillPath(alone);
    if (!targetColumns.empty()) {
        g.setColour(colour.withMultipliedAlpha(0.35f));
        g.strokePath(lineOf(targetColumns, sumGains), juce::PathStrokeType{1.5f});
    }
    g.setColour(colour);
    g.strokePath(lineOf(columns, sumGains), juce::PathStrokeType{2.5f});
}

// A point that lies outside is shown at the edge, where a hand can still take it.
juce::Point<float> EqCurve::visiblePointOf(int band) const
{
    return point::keptInside(plot(), pointOf(band));
}

void EqCurve::paintPoint(juce::Graphics& g, int band) const
{
    const auto middle = visiblePointOf(band);
    if (band == chosenBand())
        point::drawRing(g, middle, hasKeyboardFocus(false));
    if (isOff(band))
        g.beginTransparencyLayer(faintPoint);
    drawBandNumber(g, band, middle, band == chosenBand());
    drawPartBadge(g, eq().bands[static_cast<size_t>(band)].part, middle, band == chosenBand());
    if (isOff(band))
        g.endTransparencyLayer();
    if (isInNote(band))
        point::drawInNote(g, middle);
}

std::unique_ptr<juce::AccessibilityHandler> EqCurve::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

} // namespace iconsequence::mixer
