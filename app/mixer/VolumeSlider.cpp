#include "VolumeSlider.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
// One notch of a wheel on Windows, as JUCE reports it, and what it changes.
constexpr double wheelNotch = 120.0 / 256.0;
constexpr double percentPerNotch = 5.0;
} // namespace

VolumeSlider::VolumeSlider(SliderStyle style, Volume usual) : EscapableSlider(style, NoTextBox)
{
    auto range = squareLaw();
    range.interval = 1; // For the arrow keys and for screen readers.
    setNormalisableRange(range);
    setDoubleClickReturnValue(true, usual.value());
    constexpr bool controlKeyChangesSpeed = false;
    setVelocityModeParameters(1.0, 1, 0.0, controlKeyChangesSpeed);
    textFromValueFunction = [](double amount) { return juce::String(juce::roundToInt(amount)) + "%"; };
    show(usual);
}

double VolumeSlider::positionOf(double amount)
{
    return std::sqrt(amount / Volume::highest);
}

juce::NormalisableRange<double> VolumeSlider::squareLaw()
{
    return {
        static_cast<double>(Volume::lowest), static_cast<double>(Volume::highest),
        [](double, double highest, double position) { return highest * position * position; },
        [](double, double, double amount) { return positionOf(amount); },
        [](double lowest, double highest, double amount) { return juce::jlimit(lowest, highest, std::round(amount)); }};
}

void VolumeSlider::show(Volume amount)
{
    if (amount != volume())
        endDrag();
    setValue(amount.value(), juce::dontSendNotification);
}

void VolumeSlider::mouseDown(const juce::MouseEvent& event)
{
    beforeMove();
    EscapableSlider::mouseDown(event);
}

void VolumeSlider::mouseDrag(const juce::MouseEvent& event)
{
    beforeMove();
    const auto before = volume();
    EscapableSlider::mouseDrag(event);
    if (!hasDragEnded())
        tellIfItStays(before);
}

// The last movement can arrive with the release alone.
void VolumeSlider::mouseUp(const juce::MouseEvent& event)
{
    mouseDrag(event);
    EscapableSlider::mouseUp(event);
}

void VolumeSlider::mouseDoubleClick(const juce::MouseEvent& event)
{
    const auto before = volume();
    EscapableSlider::mouseDoubleClick(event);
    if (volume() == before && before.value() == juce::roundToInt(getDoubleClickReturnValue()))
        onSetAgain();
}

void VolumeSlider::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (event.mods.isAnyMouseButtonDown() || wheel.isInertial)
        return;
    beforeMove();
    const auto turned = static_cast<double>(wheel.isReversed ? -wheel.deltaY : wheel.deltaY);
    notYetScrolled += turned / wheelNotch * percentPerNotch;
    const auto whole = std::trunc(notYetScrolled);
    notYetScrolled -= whole;
    const auto before = volume();
    setValue(getValue() + whole, juce::sendNotificationSync);
    if (whole != 0)
        tellIfItStays(before);
}

bool VolumeSlider::keyPressed(const juce::KeyPress& key)
{
    beforeMove();
    const auto before = volume();
    const auto isForSlider = Slider::keyPressed(key);
    if (isForSlider)
        tellIfItStays(before);
    return isForSlider;
}

void VolumeSlider::tellIfItStays(Volume before)
{
    if (volume() == before)
        onStay();
}

} // namespace iconsequence::mixer
