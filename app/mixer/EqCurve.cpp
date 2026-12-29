#include "EqCurve.h"
#include "synth/mix/EqDesign.h"

#include <cmath>
#include <numeric>

namespace iconsequence::mixer {

namespace {
constexpr float betweenColumns = 2.0f;
constexpr float dragForStepOfQ = 6.0f;
constexpr float faintPoint = 0.45f; // The point of a band that is off, so that a person can find it again.

juce::String titleOf(int band)
{
    return "Band " + juce::String(band + 1);
}

// For people who do not see it.
juce::String inWords(const Eq& eq, const EqCurve::Bands& inNote)
{
    juce::StringArray bands;
    for (const auto& band : eq.bands) {
        const auto gain = hasGain(band.type) ? " " + gainText(band.gain) : juce::String{};
        const bool isInNote = inNote[static_cast<size_t>(bands.size())];
        bands.add(titleOf(bands.size()) + " " + textOf(band.type) + " " + hertzText(band.frequency.value()) +
                  gain + (isInNote ? " changed by the note" : ""));
    }
    return bands.joinIntoString(", ");
}

// The number of a band in a circle.
void drawBandNumber(juce::Graphics& g, int band, juce::Point<float> middle, bool isChosen)
{
    point::drawCircle(g, middle, isChosen ? look::colour::active : look::colour::panel);
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::text);
    g.setFont(look::font::label().boldened());
    const auto circle = juce::Rectangle<float>{2 * point::radius, 2 * point::radius}.withCentre(middle);
    g.drawText(juce::String(band + 1), circle, juce::Justification::centred, false);
}
} // namespace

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
    setDescription(inWords(shown, inNote)); // The end of the drag can have brought a newer one.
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

void EqCurve::showTones(const HeardTones::Levels& levels)
{
    tones = levels;
    repaint(plot().area().getSmallestIntegerContainer());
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

// At its frequency, a Low pass or a High pass is as loud as its Q says. A band that is off changes nothing.
juce::Point<float> EqCurve::pointOf(int number) const
{
    const auto& band = shown.bands[static_cast<size_t>(number)];
    if (isOff(number))
        return plot().placeOf(band.frequency.value(), 0);
    const double decibels = hasGain(band.type) ? band.gain.value() / 2.0 : 20 * std::log10(band.q.value() / 10.0);
    return plot().placeOf(band.frequency.value(), decibels);
}

std::optional<int> EqCurve::bandAt(juce::Point<float> place) const
{
    std::optional<int> nearest;
    float shortest = point::reach;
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
    if (underWheel && underWheel->pointer.getDistanceFrom(event.position) >= point::slip)
        underWheel.reset(); // A turn of the wheel alone moves a mouse by a pixel or so.
    const auto band = bandAt(event.position);
    const bool canMove = band && !isOff(*band);
    setMouseCursor(canMove ? juce::MouseCursor::UpDownLeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    if (!band)
        return setTooltip({});
    const auto index = static_cast<size_t>(*band);
    if (!canMove)
        return setTooltip(titleOf(*band) + " is off. Another Type on the pedal switches it on." +
                          (inNote[index] ? howToTakeOutOfNote : ""));
    const bool isForGain = hasGain(shown.bands[index].type);
    setTooltip(titleOf(*band) + ". Drag to change Frequency and " + (isForGain ? "Gain" : "Q") + "." +
               (isForGain ? " The wheel, or a drag with the right button, changes Q." : "") +
               (inNote[index] ? howToTakeOutOfNote : ""));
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
    held->isMoving = held->isMoving || moved.getDistanceFromOrigin() >= point::slip;
    // From where it began, so nothing adds up.
    change(held->band, movedBy(held->before, {point::withoutSlip(moved.x), point::withoutSlip(moved.y)}));
}

EqBand EqCurve::movedBy(EqBand band, juce::Point<float> distance) const
{
    if (band.type == EqBand::Type::off)
        return band; // Its sliders are grey as well.
    if (held->isForWidth) {
        band.q = narrower(band.q, juce::roundToInt((distance.x - distance.y) / dragForStepOfQ)); // Right or up.
        return band;
    }
    band.frequency = point::timesHigher(band.frequency, plot().timesHigher(distance.x));
    const double louder = plot().decibelsLouder(-distance.y);
    if (hasGain(band.type))
        band.gain = point::nearest<EqGain>(band.gain.value() + 2 * louder);
    else
        band.q = point::nearest<EqQ>(band.q.value() * juce::Decibels::decibelsToGain(louder));
    return band;
}

void EqCurve::stepBy(juce::Point<int> way)
{
    if (held)
        return; // By a hand, which goes on from where it began.
    beforeMove();
    if (getParentComponent() == nullptr) // The EQ may be gone.
        return;
    if (isOff(chosen))
        return;
    const auto band = static_cast<size_t>(chosen);
    const auto& settings = eqBandSettings()[band];
    const auto& gainOrQ = hasGain(shown.bands[band].type) ? settings.gain : settings.q;
    const auto moved = point::stepped(point::stepped(shown, settings.frequency, way.x), gainOrQ, way.y);
    changeByStep(chosen, std::get<Eq>(moved).bands[band]);
}

void EqCurve::changeByStep(int band, const EqBand& changed)
{
    if (std::exchange(lastStepped, band) != band) {
        onGrab(band); // Held for no time at all, it ends the step to undo before this one.
        onLetGo();
    }
    change(band, changed);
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
    if (!hasGain(changed.type))
        return; // Its gain counts for nothing, and comes back with another type.
    changed.gain = EqGain{0};
    lastStepped.reset(); // The wheel after this is another step to undo.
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
    if (isOff(band))
        return;
    auto changed = shown.bands[static_cast<size_t>(band)];
    changed.q = narrower(changed.q, turned);
    changeByStep(band, changed);
}

void EqCurve::workOut()
{
    columns.clear();
    const EqResponse response{asHeard(shown), sampleRate};
    const double highest = 0.499 * sampleRate; // Nothing above half of it can sound, so the curve ends there.
    const auto ground = plot();
    for (float x = 0; x < ground.area().getWidth() + betweenColumns; x += betweenColumns) {
        const double hertz = EqFrequency::lowest * ground.timesHigher(x);
        if (hertz > highest)
            break;
        auto& gains = columns.emplace_back();
        for (size_t band = 0; band < gains.size(); ++band)
            gains[band] = static_cast<float>(response.gainAt(band, hertz));
    }
}

void EqCurve::paint(juce::Graphics& g)
{
    plot().paint(g, tones);
    paintCurves(g);
    for (int band = 0; band < Eq::bandCount; ++band)
        if (band != chosen)
            paintPoint(g, band);
    paintPoint(g, chosen); // Over the others.
}

void EqCurve::paintCurves(juce::Graphics& g) const
{
    const auto ground = plot();
    const auto area = ground.area();
    const auto lineOf = [&](const std::function<float(const Gains&)>& decibelsOf) {
        const auto heightOf = [&](const Gains& gains) {
            return juce::jlimit(area.getY() - 4, area.getBottom() + 4, ground.yOf(decibelsOf(gains)));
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
    alone.lineTo(alone.getCurrentPosition().x, ground.yOf(0));
    alone.lineTo(area.getX(), ground.yOf(0));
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
    return point::keptInside(plot(), pointOf(band));
}

void EqCurve::paintPoint(juce::Graphics& g, int band) const
{
    const auto middle = visiblePointOf(band);
    if (band == chosen)
        point::drawRing(g, middle, hasKeyboardFocus(false));
    if (isOff(band))
        g.beginTransparencyLayer(faintPoint);
    drawBandNumber(g, band, middle, band == chosen);
    if (isOff(band))
        g.endTransparencyLayer();
    if (inNote[static_cast<size_t>(band)])
        point::drawInNote(g, middle);
}

std::unique_ptr<juce::AccessibilityHandler> EqCurve::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

} // namespace iconsequence::mixer
