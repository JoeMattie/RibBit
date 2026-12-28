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
constexpr float loudestTone = 0;    // At the top, in decibels. The spectrum has a scale of its own.
constexpr float numberRadius = 10.0f;
constexpr int edgeInNote = 30;                          // The width of the edge around a point.
constexpr float reach = look::size::touchTarget / 2.0f; // Around the middle of a point
constexpr float tapSlip = 5.0f;                         // How far the mouse or a finger may slip in any direction.
constexpr float dragForStepOfQ = 6.0f;

// A hand can go so far beyond the edge that the number would be too large for an int.
template <typename Amount>
Amount withinReach(double value)
{
    return Amount{juce::roundToInt(juce::jlimit<double>(Amount::lowest, Amount::highest, value))};
}

float withoutSlip(float moved)
{
    return moved - juce::jlimit(-tapSlip, tapSlip, moved);
}

juce::String titleOf(int band)
{
    return "Band " + juce::String(band + 1);
}

// For people who do not see it.
juce::String inWords(const Eq& eq, const EqCurve::Bands& inNote)
{
    juce::StringArray bands;
    for (const auto& band : eq.bands) {
        const auto gain = band.type == EqBand::Type::pass ? juce::String{} : " " + gainText(band.gain);
        const bool isInNote = inNote[static_cast<size_t>(bands.size())];
        bands.add(titleOf(bands.size()) + " " + nameOf(band.type) + " " + hertzText(band.frequency.value()) + gain +
                  (isInNote ? " changed by the note" : ""));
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
    setDescription(inWords(shown, inNote));
    setOpaque(true);
}

void EqCurve::show(const Eq& eq)
{
    const auto before = std::exchange(shown, eq);
    if (before == eq)
        return;
    // While a song plays, automation can move the other bands along.
    const auto isAnother = [&](int number) {
        const auto band = static_cast<size_t>(number);
        return before.bands[band] != eq.bands[band];
    };
    if (held && isAnother(held->band))
        forgetInput(); // Or the hand would write over what came from elsewhere.
    if (underWheel && isAnother(underWheel->band))
        underWheel.reset();
    setDescription(inWords(eq, inNote));
    workOut();
    repaint();
}

void EqCurve::showInNote(const Bands& bands)
{
    if (std::exchange(inNote, bands) == bands)
        return;
    setTooltip({}); // The next movement over a point gives it again.
    setDescription(inWords(shown, inNote));
    repaint();
}

void EqCurve::showSpectrum(const EqSpectrum::Levels& levels)
{
    spectrum = levels;
    repaint(plot().getSmallestIntegerContainer());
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

std::optional<int> EqCurve::bandAt(juce::Point<float> place) const
{
    std::optional<int> nearest;
    float shortest = reach;
    const auto tryBand = [&](int band) {
        if (const auto distance = place.getDistanceFrom(visiblePointOf(band)); distance < shortest) {
            nearest = band;
            shortest = distance;
        }
    };
    tryBand(chosen); // It lies over others in the same place.
    for (int band = 0; band < Eq::bandCount; ++band)
        tryBand(band);
    return nearest;
}

void EqCurve::mouseMove(const juce::MouseEvent& event)
{
    if (underWheel && underWheel->pointer.getDistanceFrom(event.position) >= tapSlip)
        underWheel.reset(); // A turn of the wheel alone moves a mouse by a pixel or so.
    const auto band = bandAt(event.position);
    setMouseCursor(band ? juce::MouseCursor::UpDownLeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    setTooltip(band && inNote[static_cast<size_t>(*band)] ? titleOf(*band) + howToTakeOutOfNote : juce::String{});
}

void EqCurve::mouseDown(const juce::MouseEvent& event)
{
    if (held)
        return; // By another finger.
    beforeMove();
    const auto band = bandAt(event.position);
    if (!band || getParentComponent() == nullptr) // The EQ may be gone.
        return;
    // On a Mac, a click with Ctrl counts as one with the right button.
    held.emplace(
        Held{*band, event.source.getIndex(), event.mods.isPopupMenu(), shown.bands[static_cast<size_t>(*band)]});
    underWheel.reset();
    escape.pressed();
    onTouch(*band);
    onGrab(*band);
}

bool EqCurve::isHeldBy(const juce::MouseEvent& event) const
{
    return held && held->finger == event.source.getIndex();
}

void EqCurve::mouseDrag(const juce::MouseEvent& event)
{
    if (isHeldBy(event))
        beforeMove();
    if (!isHeldBy(event)) // Also after beforeMove().
        return;
    const auto moved = event.position - event.mouseDownPosition;
    held->isMoving = held->isMoving || moved.getDistanceFromOrigin() >= tapSlip;
    // From where it began, so nothing adds up.
    change(held->band, movedBy(held->before, {withoutSlip(moved.x), withoutSlip(moved.y)}));
}

EqBand EqCurve::movedBy(EqBand band, juce::Point<float> distance) const
{
    if (held->isForWidth) {
        band.q = narrower(band.q, juce::roundToInt(-distance.y / dragForStepOfQ));
        return band;
    }
    const auto area = plot();
    const double timesHigher = std::pow(10.0, tenfolds * distance.x / area.getWidth());
    band.frequency = withinReach<EqFrequency>(band.frequency.value() * timesHigher);
    const double louder = -distance.y * mostDecibels / (area.getHeight() / 2);
    if (band.type == EqBand::Type::pass)
        band.q = withinReach<EqQ>(band.q.value() * juce::Decibels::decibelsToGain(louder));
    else
        band.gain = withinReach<EqGain>(band.gain.value() + 2 * louder);
    return band;
}

void EqCurve::change(int band, const EqBand& changed)
{
    if (std::exchange(shown.bands[static_cast<size_t>(band)], changed) == changed)
        return;
    setDescription(inWords(shown, inNote));
    workOut();
    repaint();
    onMove(band, shown);
}

// The last movement can arrive with the release alone.
void EqCurve::mouseUp(const juce::MouseEvent& event)
{
    mouseDrag(event);
    if (!isHeldBy(event))
        return;
    const auto released = *held;
    forgetInput();
    if (released.isForWidth && !released.isMoving)
        onRightClick(released.band);
}

void EqCurve::forgetInput()
{
    if (!std::exchange(held, std::nullopt))
        return;
    escape.released();
    onLetGo();
}

void EqCurve::takeBack()
{
    if (held)
        beforeMove();
    if (!held) // Also after beforeMove().
        return;
    onTakeBack();
    forgetInput();
}

// JUCE calls this after the second release.
void EqCurve::mouseDoubleClick(const juce::MouseEvent& event)
{
    if (held || event.mods.isPopupMenu())
        return;
    beforeMove();
    const auto band = bandAt(event.position);
    if (!band || getParentComponent() == nullptr) // The EQ may be gone.
        return;
    auto changed = shown.bands[static_cast<size_t>(*band)];
    if (changed.type == EqBand::Type::pass)
        return; // Its gain counts for nothing, and comes back with another type.
    changed.gain = EqGain{0};
    lastTurned.reset(); // The wheel after this is another step to undo.
    change(*band, changed);
}

void EqCurve::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (held || event.mods.isAnyMouseButtonDown() || wheel.isInertial)
        return;
    beforeMove();
    if (getParentComponent() == nullptr) // The EQ may be gone.
        return;
    if (!underWheel)
        if (const auto band = bandAt(event.position))
            underWheel = UnderWheel{*band, event.position};
    if (!underWheel)
        return Component::mouseWheelMove(event, wheel);
    const int turned = notches.add(movementOverValue(wheel, event.mods), wheel.isSmooth);
    if (turned == 0)
        return;
    const int band = underWheel->band;
    onTouch(band);
    if (std::exchange(lastTurned, band) != band) {
        onGrab(band); // Held for no time at all, it ends the step to undo before this one.
        onLetGo();
    }
    auto changed = shown.bands[static_cast<size_t>(band)];
    changed.q = narrower(changed.q, turned);
    change(band, changed);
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
    paintSpectrum(g);
    paintScale(g);
    paintCurves(g);
    for (int band = 0; band < Eq::bandCount; ++band)
        if (band != chosen)
            paintPoint(g, band);
    paintPoint(g, chosen); // Over the others.
}

void EqCurve::paintSpectrum(juce::Graphics& g) const
{
    const auto area = plot();
    const auto under = area.getBottom() + 1; // So that silence leaves no line.
    const float columnWidth = area.getWidth() / EqSpectrum::columnCount;
    const auto heightOf = [&](float level) {
        return under - area.getHeight() * (level - EqSpectrum::bottom) / (loudestTone - EqSpectrum::bottom);
    };
    juce::Path tones;
    tones.startNewSubPath(area.getX(), heightOf(spectrum.front()));
    for (size_t column = 0; column < spectrum.size(); ++column)
        tones.lineTo(area.getX() + (static_cast<float>(column) + 0.5f) * columnWidth, heightOf(spectrum[column]));
    tones.lineTo(area.getRight(), heightOf(spectrum.back()));

    const juce::Graphics::ScopedSaveState beforeClip{g};
    g.reduceClipRegion(area.toNearestInt());
    g.setColour(look::colour::outline.withMultipliedAlpha(0.7f));
    g.strokePath(tones, juce::PathStrokeType{1.0f});
    tones.lineTo(area.getRight(), under);
    tones.lineTo(area.getX(), under);
    tones.closeSubPath();
    g.setColour(look::colour::outline.withMultipliedAlpha(0.35f));
    g.fillPath(tones);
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

// A point that lies outside is shown at the edge, where a hand can still take it.
juce::Point<float> EqCurve::visiblePointOf(int band) const
{
    return plot().reduced(numberRadius).getConstrainedPoint(pointOf(band));
}

void EqCurve::paintPoint(juce::Graphics& g, int band) const
{
    const auto middle = visiblePointOf(band);
    if (band == chosen) {
        g.setColour(look::colour::text.withMultipliedAlpha(0.6f));
        g.drawEllipse(juce::Rectangle<float>{28, 28}.withCentre(middle), look::size::outline);
    }
    drawBandNumber(g, band, middle, band == chosen);
    if (!inNote[static_cast<size_t>(band)])
        return;
    const juce::Graphics::ScopedSaveState aroundPoint{g};
    g.addTransform(juce::AffineTransform::translation(middle));
    look::drawInNote(g, juce::Rectangle<int>{edgeInNote, edgeInNote}.withCentre({}));
}

std::unique_ptr<juce::AccessibilityHandler> EqCurve::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

} // namespace iconsequence::mixer
