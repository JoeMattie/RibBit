#include "FilterCurve.h"
#include "pedals/ToadFilter.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
juce::String percentOf(Resonance resonance)
{
    return juce::String(resonance.value()) + "%";
}

double decibelsPerPercent()
{
    static const double all = loudnessAtCutoff(Resonance{100}) - loudnessAtCutoff(Resonance{0});
    return all / 100;
}
} // namespace

FilterCurve::FilterCurve()
{
    setTitle("Curve of the filter");
    setOpaque(true);
    nameIt();
}

// For people who do not see it.
void FilterCurve::nameIt()
{
    const auto type = shown.type == TrackFilter::Type::low    ? "Low"
                      : shown.type == TrackFilter::Type::band ? "Band"
                                                              : "High";
    const auto steeper = shown.slope == TrackFilter::Slope::of24 ? " with 24 dB" : "";
    setDescription(juce::String{type} + steeper + ", Cutoff " + hertzText(shown.cutoff.value()) + ", Resonance " +
                   percentOf(shown.resonance) + (isInNote ? ", changed by the note" : ""));
}

void FilterCurve::show(const TrackFilter& filter)
{
    const auto before = std::exchange(shown, filter);
    if (before == filter)
        return;
    if (before.cutoff != filter.cutoff || before.resonance != filter.resonance) {
        forgetInput(); // Or the hand would write over what came from elsewhere.
        pointerOfWheel.reset();
    }
    nameIt();
    repaint();
}

void FilterCurve::showInNote(bool isIt)
{
    if (std::exchange(isInNote, isIt) == isIt)
        return;
    setTooltip({}); // The next movement over the point gives it again.
    nameIt();
    repaint();
}

void FilterCurve::showTones(const HeardTones::Levels& levels)
{
    tones = levels;
    repaint(plot().area().getSmallestIntegerContainer());
}

void FilterCurve::showCutoff(std::optional<Cutoff> cutoff)
{
    if (std::exchange(swinging, cutoff) != cutoff)
        repaint(plot().area().getSmallestIntegerContainer());
}

void FilterCurve::setSampleRate(double rate)
{
    if (!juce::exactlyEqual(std::exchange(sampleRate, rate), rate))
        repaint();
}

juce::Point<float> FilterCurve::placeOfPoint() const
{
    const auto ground = plot();
    return point::keptInside(ground, ground.placeOf(shown.cutoff.value(), loudnessAtCutoff(shown.resonance)));
}

bool FilterCurve::isAtPoint(juce::Point<float> place) const
{
    return place.getDistanceFrom(placeOfPoint()) < point::reach;
}

void FilterCurve::mouseMove(const juce::MouseEvent& event)
{
    if (pointerOfWheel && pointerOfWheel->getDistanceFrom(event.position) >= point::slip)
        pointerOfWheel.reset(); // A turn of the wheel alone moves a mouse by a pixel or so.
    const bool isThere = isAtPoint(event.position);
    setMouseCursor(isThere ? juce::MouseCursor::UpDownLeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    if (!isThere)
        return setTooltip({});
    const TrackFilter usual;
    setTooltip("Drag to the side to change Cutoff, up or down to change Resonance.\n"
               "The wheel, or a drag with the right button, changes only Resonance. Double-click to return to " +
               hertzText(usual.cutoff.value()) + " and " + percentOf(usual.resonance) + "." +
               (isInNote ? howToTakeOutOfNote : ""));
}

void FilterCurve::mouseDown(const juce::MouseEvent& event)
{
    if (held)
        return; // By another finger.
    beforeMove();
    if (!isAtPoint(event.position) || getParentComponent() == nullptr) // The filter may be gone.
        return;
    // On a Mac, a click with Ctrl counts as one with the right button.
    held.emplace(Held{event.source.getIndex(), event.mods.isPopupMenu(), shown});
    pointerOfWheel.reset();
    escape.pressed();
    onGrab();
}

bool FilterCurve::isHeldBy(const juce::MouseEvent& event) const
{
    return held && held->finger == event.source.getIndex();
}

void FilterCurve::mouseDrag(const juce::MouseEvent& event)
{
    if (isHeldBy(event))
        beforeMove();
    if (!isHeldBy(event)) // Also after beforeMove().
        return;
    const auto moved = event.position - event.mouseDownPosition;
    held->isMoving = held->isMoving || moved.getDistanceFromOrigin() >= point::slip;
    change(movedBy({point::withoutSlip(moved.x), point::withoutSlip(moved.y)}));
}

// From where it began, so nothing adds up.
TrackFilter FilterCurve::movedBy(juce::Point<float> distance) const
{
    const auto ground = plot();
    auto filter = shown;
    filter.resonance = point::nearest<Resonance>(held->before.resonance.value() +
                                                 ground.decibelsLouder(-distance.y) / decibelsPerPercent());
    if (!held->isForResonance)
        filter.cutoff = point::timesHigher(held->before.cutoff, ground.timesHigher(distance.x));
    return filter;
}

void FilterCurve::stepBy(juce::Point<int> way)
{
    if (held)
        return; // By a hand, which goes on from where it began.
    beforeMove();
    if (getParentComponent() == nullptr) // The filter may be gone.
        return;
    static const auto& cutoff = *sliderFor(*controlOf(TrackFilter{}, "cutoff"));
    static const auto& resonance = *sliderFor(*controlOf(TrackFilter{}, "resonance"));
    change(std::get<TrackFilter>(point::stepped(point::stepped(shown, cutoff, way.x), resonance, way.y)));
}

void FilterCurve::change(const TrackFilter& filter)
{
    if (std::exchange(shown, filter) == filter)
        return;
    nameIt();
    repaint();
    onMove(filter);
}

// The last movement can arrive with the release alone.
void FilterCurve::mouseUp(const juce::MouseEvent& event)
{
    mouseDrag(event);
    if (!isHeldBy(event))
        return;
    const auto released = *held;
    forgetInput();
    if (released.isForResonance && !released.isMoving)
        onRightClick();
}

void FilterCurve::forgetInput()
{
    if (!std::exchange(held, std::nullopt))
        return;
    escape.released();
    onLetGo();
}

void FilterCurve::takeBack()
{
    if (held)
        beforeMove();
    if (!held) // Also after beforeMove().
        return;
    onTakeBack();
    forgetInput();
}

// JUCE calls this after the second release.
void FilterCurve::mouseDoubleClick(const juce::MouseEvent& event)
{
    if (held || event.mods.isPopupMenu())
        return;
    beforeMove();
    if (!isAtPoint(event.position) || getParentComponent() == nullptr) // The filter may be gone.
        return;
    const TrackFilter usual;
    auto filter = shown;
    filter.cutoff = usual.cutoff;
    filter.resonance = usual.resonance;
    onGrab(); // The wheel after this is another step to undo.
    change(filter);
    onLetGo();
}

void FilterCurve::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (held || event.mods.isAnyMouseButtonDown() || wheel.isInertial)
        return;
    beforeMove();
    if (getParentComponent() == nullptr) // The filter may be gone.
        return;
    if (!pointerOfWheel && isAtPoint(event.position))
        pointerOfWheel = event.position;
    if (!pointerOfWheel)
        return Component::mouseWheelMove(event, wheel);
    auto filter = shown;
    const int turned = notches.add(movementOverValue(wheel, event.mods), wheel.isSmooth);
    filter.resonance = point::nearest<Resonance>(filter.resonance.value() + turned);
    change(filter);
}

juce::Path FilterCurve::curveIn(const TonePlot& ground) const
{
    constexpr float step = 2;
    const auto area = ground.area();
    const double highest = 0.499 * sampleRate; // Nothing above half of it can sound, so the curve ends there.
    auto heard = shown;
    heard.cutoff = swinging.value_or(shown.cutoff);
    const auto pointAt = [&](float x) {
        const auto y = ground.yOf(loudnessAt(heard, ground.hertzAt(x), sampleRate));
        return juce::Point{x, juce::jlimit(area.getY() - 4, area.getBottom() + 4, y)};
    };
    juce::Path curve;
    curve.startNewSubPath(pointAt(area.getX()));
    for (float x = area.getX() + step; x < area.getRight() + step && ground.hertzAt(x) <= highest; x += step)
        curve.lineTo(pointAt(x));
    return curve;
}

void FilterCurve::paint(juce::Graphics& g)
{
    const auto ground = plot();
    const auto area = ground.area();
    ground.paint(g, tones);
    const auto colour = shown.isOn ? look::colour::active : look::colour::outline;
    {
        const juce::Graphics::ScopedSaveState beforeClip{g};
        g.reduceClipRegion(area.toNearestInt());
        const auto curve = curveIn(ground);
        auto through = curve;
        through.lineTo(curve.getCurrentPosition().x, area.getBottom());
        through.lineTo(area.getX(), area.getBottom());
        through.closeSubPath();
        g.setColour(colour.withMultipliedAlpha(0.2f));
        g.fillPath(through);
        g.setColour(colour);
        g.strokePath(curve, juce::PathStrokeType{2.5f});
    }
    const auto middle = placeOfPoint();
    point::drawRing(g, middle, hasKeyboardFocus(false));
    point::drawCircle(g, middle, look::colour::active);
    if (isInNote)
        point::drawInNote(g, middle);
}

std::unique_ptr<juce::AccessibilityHandler> FilterCurve::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

} // namespace iconsequence::mixer
