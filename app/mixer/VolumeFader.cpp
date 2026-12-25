#include "VolumeFader.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
// How far the mouse or a finger may slip during a tap.
constexpr float tapSlip = 5.0f;

// One notch of a wheel on Windows, as JUCE reports it, and what it changes.
constexpr double wheelNotch = 120.0 / 256.0;
constexpr double percentPerNotch = 5.0;

double positionOf(double amount)
{
    return std::sqrt(amount / Volume::highest);
}

juce::NormalisableRange<double> squareLaw()
{
    return {
        static_cast<double>(Volume::lowest), static_cast<double>(Volume::highest),
        [](double, double highest, double position) { return highest * position * position; },
        [](double, double, double amount) { return positionOf(amount); },
        [](double lowest, double highest, double amount) { return juce::jlimit(lowest, highest, std::round(amount)); }};
}
} // namespace

VolumeFader::VolumeFader(Volume usualVolume) : Slider(LinearVertical, NoTextBox), usual(usualVolume.value())
{
    auto range = squareLaw();
    range.interval = 1; // For the arrow keys and for screen readers.
    setNormalisableRange(range);
    setDoubleClickReturnValue(true, usual);
    setSliderSnapsToMousePosition(false);
    constexpr bool controlKeyChangesSpeed = false;
    setVelocityModeParameters(1.0, 1, 0.0, controlKeyChangesSpeed);
    textFromValueFunction = [](double amount) { return juce::String(juce::roundToInt(amount)) + "%"; };
    setWantsKeyboardFocus(true);
    show(usualVolume);
}

void VolumeFader::show(Volume amount)
{
    if (amount != volume())
        endDrag();
    setValue(amount.value(), juce::dontSendNotification);
}

void VolumeFader::resized()
{
    Slider::resized();
    setMouseDragSensitivity(juce::jmax(1, juce::roundToInt(travel())));
}

void VolumeFader::mouseDown(const juce::MouseEvent& event)
{
    beforeMove();
    isMoving = false;
    isDragOver = false;
    slipped = 0;
    Slider::mouseDown(event);
}

void VolumeFader::mouseDrag(const juce::MouseEvent& event)
{
    beforeMove();
    const auto moved = event.position.y - event.mouseDownPosition.y;
    if (isDragOver || (!isMoving && std::abs(moved) < tapSlip))
        return;
    if (!std::exchange(isMoving, true))
        slipped = std::copysign(tapSlip, moved); // Begins where it stands, without a jump.
    Slider::mouseDrag(event.withNewPosition(event.position.translated(0, -slipped)));
}

// The last movement can arrive with the release alone.
void VolumeFader::mouseUp(const juce::MouseEvent& event)
{
    mouseDrag(event);
    Slider::mouseUp(event);
}

void VolumeFader::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (event.mods.isAnyMouseButtonDown() || wheel.isInertial)
        return;
    beforeMove();
    const auto turned = static_cast<double>(wheel.isReversed ? -wheel.deltaY : wheel.deltaY);
    notYetScrolled += turned / wheelNotch * percentPerNotch;
    const auto whole = std::trunc(notYetScrolled);
    notYetScrolled -= whole;
    setValue(getValue() + whole, juce::sendNotificationSync);
}

bool VolumeFader::keyPressed(const juce::KeyPress& key)
{
    beforeMove();
    return Slider::keyPressed(key);
}

// Where the middle of the cap is.
float VolumeFader::heightOf(double amount) const
{
    return static_cast<float>(getHeight()) - capHeight / 2 - static_cast<float>(positionOf(amount)) * travel();
}

void VolumeFader::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    constexpr float arrowWidth = 5.0f;
    const auto besideArrow = area.withTrimmedLeft(arrowWidth + 1.0f);
    const auto middle = besideArrow.getCentreX();
    const auto top = heightOf(Volume::highest);
    const auto bottom = heightOf(Volume::lowest);
    const auto capY = heightOf(getValue());

    constexpr float slotWidth = 6.0f;
    const auto slot = juce::Rectangle{middle - slotWidth / 2, top, slotWidth, bottom - top};
    g.setColour(look::colour::page);
    g.fillRoundedRectangle(slot, slotWidth / 2);
    g.setColour(look::colour::outline);
    g.drawRoundedRectangle(slot, slotWidth / 2, 1.0f);
    g.setColour(look::colour::active);
    g.fillRoundedRectangle(slot.withTop(capY), slotWidth / 2);

    // A short line for every quarter of the amount, and an arrow at the usual one.
    constexpr float nearSlot = 4.5f;
    constexpr float tickLength = 4.0f;
    g.setColour(look::colour::outline);
    for (const int amount : {0, 25, 50, 75, 100})
        for (const auto x : {middle - nearSlot - tickLength, middle + nearSlot})
            g.fillRect(juce::Rectangle{x, heightOf(amount) - 0.5f, tickLength, 1.0f});
    juce::Path arrow;
    const auto usualY = heightOf(usual);
    arrow.addTriangle({area.getX(), usualY - 4.0f}, {area.getX(), usualY + 4.0f}, {area.getX() + arrowWidth, usualY});
    g.setColour(look::colour::textQuiet);
    g.fillPath(arrow);

    const bool isFocused = hasKeyboardFocus(false);
    const auto cap = juce::Rectangle{besideArrow.getWidth() - 1.0f, capHeight}.withCentre({middle, capY});
    const auto thickness = isFocused ? look::size::focusRing : look::size::outline;
    const auto shade = isMouseButtonDown() ? 0.25f : (isMouseOver() ? 0.1f : 0.0f);
    g.setColour(look::colour::control.interpolatedWith(look::colour::text, shade));
    g.fillRoundedRectangle(cap, 4.0f);
    g.setColour(isFocused ? look::colour::focus : look::colour::outline);
    g.drawRoundedRectangle(cap.reduced(thickness / 2), 4.0f, thickness);
    g.setColour(look::colour::text);
    g.fillRect(cap.withSizeKeepingCentre(cap.getWidth() - 8.0f, 2.0f));
}

} // namespace iconsequence::mixer
