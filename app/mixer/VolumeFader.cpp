#include "VolumeFader.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
// How far the mouse or a finger may slip during a tap.
constexpr float tapSlip = 5.0f;
} // namespace

VolumeFader::VolumeFader(Volume usualVolume) : VolumeSlider(LinearVertical, usualVolume), usual(usualVolume.value())
{
    setSliderSnapsToMousePosition(false);
    setWantsKeyboardFocus(true);
}

void VolumeFader::resized()
{
    Slider::resized();
    setMouseDragSensitivity(juce::jmax(1, juce::roundToInt(travel())));
}

void VolumeFader::mouseDown(const juce::MouseEvent& event)
{
    if (isPressFromOther(event))
        return;
    isMoving = false;
    slipped = 0;
    VolumeSlider::mouseDown(event);
}

void VolumeFader::mouseDrag(const juce::MouseEvent& event)
{
    if (isFromOther(event))
        return;
    const auto moved = event.position.y - event.mouseDownPosition.y;
    if (!isMoving && std::abs(moved) < tapSlip)
        return;
    if (!std::exchange(isMoving, true))
        slipped = std::copysign(tapSlip, moved); // Begins where it stands, without a jump.
    VolumeSlider::mouseDrag(event.withNewPosition(event.position.translated(0, -slipped)));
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
