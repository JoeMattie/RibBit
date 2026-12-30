#include "EqPoints.h"
#include "../controls/RightClick.h"
#include "EqSettings.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr float dragForStepOfQ = 6.0f;

// What the point of a band stands for.
PointsOfEffect::Settings settingsOfBand(int band)
{
    static constexpr std::array<const char*, Eq::bandCount> partIds{"band.1.part", "band.2.part", "band.3.part",
                                                                    "band.4.part", "band.5.part"};
    const auto& [type, frequency, gain, q, slope, shift, threshold] = eqBandSettings()[static_cast<size_t>(band)];
    return {type.id, frequency.id, gain.id, q.id, slope.id, shift.id, threshold.id, partIds[static_cast<size_t>(band)]};
}
} // namespace

juce::String EqPoints::titleOf(int band)
{
    return "Band " + juce::String(band + 1);
}

void EqPoints::show(const Eq& now)
{
    const auto before = std::exchange(shown, now);
    if (before == now)
        return;
    // While a song plays, automation can move the other bands along.
    const auto isAnother = [&](int number) {
        const auto band = static_cast<size_t>(number);
        return before.bands[band] != now.bands[band];
    };
    if (held && isAnother(held->band))
        forgetInput(); // Or the hand would write over what came from elsewhere.
    if (underWheel && isAnother(underWheel->band))
        underWheel.reset();
    settingsHaveChanged(); // The end of the drag can have brought newer ones.
}

void EqPoints::showInNote(const Bands& bands)
{
    if (std::exchange(inNote, bands) == bands)
        return;
    setTooltip({}); // The next movement over a point gives it again.
    settingsHaveChanged();
}

void EqPoints::choose(int band)
{
    if (std::exchange(chosen, band) != band)
        repaint();
}

// At its frequency, a Low pass or a High pass is as loud as its Q says. A band that is off changes nothing.
juce::Point<float> EqPoints::pointOf(int number) const
{
    const auto& band = shown.bands[static_cast<size_t>(number)];
    if (isOff(number))
        return plot().placeOf(band.frequency.value(), 0);
    const double decibels = hasGain(band.type) ? band.gain.value() / 2.0 : 20 * std::log10(band.q.value() / 10.0);
    return plot().placeOf(band.frequency.value(), decibels);
}

std::optional<int> EqPoints::bandAt(juce::Point<float> place) const
{
    std::optional<int> nearest;
    float shortest = reach();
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

// A turn of the wheel alone moves a mouse by a pixel or so.
void EqPoints::forgetWheelAwayFrom(juce::Point<float> pointer)
{
    if (underWheel && underWheel->pointer.getDistanceFrom(pointer) >= point::slip)
        underWheel.reset();
}

void EqPoints::mouseMove(const juce::MouseEvent& event)
{
    forgetWheelAwayFrom(event.position);
    const auto band = bandAt(event.position);
    const bool canMove = band && !isOff(*band);
    setMouseCursor(canMove ? juce::MouseCursor::UpDownLeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    if (!band)
        return setTooltip(hintBesidePoints());
    if (!canMove)
        return setTooltip(titleOf(*band) + " is off. Another Type on the pedal switches it on." +
                          (isInNote(*band) ? howToTakeOutOfNote : ""));
    const bool isForGain = hasGain(shown.bands[static_cast<size_t>(*band)].type);
    setTooltip(titleOf(*band) + ". Drag to change Frequency and " + (isForGain ? "Gain" : "Q") + "." +
               (isForGain ? " The wheel, or a drag with the right button, changes Q." : "") +
               (isInNote(*band) ? howToTakeOutOfNote : ""));
}

void EqPoints::mouseDown(const juce::MouseEvent& event)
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

bool EqPoints::isHeldBy(const juce::MouseEvent& event) const
{
    return held && held->finger == event.source.getIndex();
}

void EqPoints::mouseDrag(const juce::MouseEvent& event)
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

EqBand EqPoints::movedBy(EqBand band, juce::Point<float> distance) const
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

void EqPoints::stepBy(juce::Point<int> way)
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

void EqPoints::changeByStep(int band, const EqBand& changed)
{
    if (std::exchange(lastStepped, band) != band) {
        onGrab(band); // Held for no time at all, it ends the step to undo before this one.
        onLetGo();
    }
    change(band, changed);
}

void EqPoints::change(int band, const EqBand& changed)
{
    if (std::exchange(shown.bands[static_cast<size_t>(band)], changed) == changed)
        return;
    settingsHaveChanged();
    onMove(band, shown);
}

// The last movement can arrive with the release alone.
void EqPoints::mouseUp(const juce::MouseEvent& event)
{
    mouseDrag(event);
    if (!isHeldBy(event))
        return;
    const auto released = *held;
    forgetInput();
    if (released.isForWidth && !released.isMoving)
        onRightClick(released.band);
}

void EqPoints::forgetInput()
{
    if (!std::exchange(held, std::nullopt))
        return;
    escape.released();
    onLetGo();
}

void EqPoints::takeBack()
{
    if (held)
        beforeMove();
    if (!held) // Also after beforeMove().
        return;
    onTakeBack();
    forgetInput();
}

// JUCE calls this after the second release.
void EqPoints::mouseDoubleClick(const juce::MouseEvent& event)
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

void EqPoints::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (held || event.mods.isAnyMouseButtonDown())
        return;
    forgetWheelAwayFrom(event.position);
    const auto bandBelow = [&] { return underWheel ? std::optional{underWheel->band} : bandAt(event.position); };
    if (!bandBelow())
        return Component::mouseWheelMove(event, wheel);
    beforeMove();
    const auto below = bandBelow();
    if (!below || getParentComponent() == nullptr) // The EQ may be gone.
        return;
    if (isWheelTaken(event, wheel) || wheel.isInertial)
        return;
    if (!underWheel)
        underWheel = UnderWheel{*below, event.position};
    const int turned = notches.add(movementOverValue(wheel, event.mods), wheel.isSmooth);
    if (turned == 0)
        return;
    const int band = *below;
    onTouch(band);
    if (isOff(band))
        return;
    auto changed = shown.bands[static_cast<size_t>(band)];
    changed.q = narrower(changed.q, turned);
    changeByStep(band, changed);
}

void connect(EqPoints& points, PointsOfEffect& effect)
{
    points.onTouch = [&effect](int band) { effect.onChooseBand(band); };
    points.onGrab = [&effect](int band) { effect.onGrab(settingsOfBand(band)); };
    points.onMove = [&effect](int band, const Eq& eq) { effect.onMove(settingsOfBand(band), eq); };
    points.onTakeBack = [&effect] { effect.onTakeBack(); };
    points.onLetGo = [&effect] { effect.onLetGo(); };
    points.onRightClick = [&effect](int band) { effect.onTakeOutOfNote(settingsOfBand(band)); };
    points.beforeMove = [&effect] { effect.beforePress(); };
}

EqPoints::Bands bandsInNote(const PointsOfEffect& effect)
{
    EqPoints::Bands bands{};
    for (int band = 0; band < Eq::bandCount; ++band)
        bands[static_cast<size_t>(band)] = std::ranges::any_of(settingsOfBand(band), effect.isInNote);
    return bands;
}

} // namespace iconsequence::mixer
