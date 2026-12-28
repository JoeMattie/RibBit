#include "MixerSlider.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
// One notch of a wheel on Windows, as JUCE reports it.
constexpr double wheelNotch = 120.0 / 256.0;
} // namespace

MixerSlider::MixerSlider(SliderStyle style, int amountPerNotch)
    : EscapableSlider(style, NoTextBox), perNotch(amountPerNotch)
{
    constexpr bool controlKeyChangesSpeed = false;
    setVelocityModeParameters(1.0, 1, 0.0, controlKeyChangesSpeed);
}

void MixerSlider::showAmount(int amountToShow)
{
    if (amountToShow != amount())
        endDrag();
    setValue(amountToShow, juce::dontSendNotification);
}

void MixerSlider::mouseDown(const juce::MouseEvent& event)
{
    beforeMove();
    EscapableSlider::mouseDown(event);
}

void MixerSlider::mouseDrag(const juce::MouseEvent& event)
{
    beforeMove();
    const int before = amount();
    EscapableSlider::mouseDrag(event);
    if (!hasDragEnded())
        tellIfItStays(before);
}

// The last movement can arrive with the release alone.
void MixerSlider::mouseUp(const juce::MouseEvent& event)
{
    mouseDrag(event);
    EscapableSlider::mouseUp(event);
}

void MixerSlider::mouseDoubleClick(const juce::MouseEvent& event)
{
    if (isFromOther(event))
        return;
    const int before = amount();
    EscapableSlider::mouseDoubleClick(event);
    if (amount() == before && before == juce::roundToInt(getDoubleClickReturnValue()))
        onSetAgain();
}

void MixerSlider::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (event.mods.isAnyMouseButtonDown() || wheel.isInertial)
        return;
    beforeMove();
    const auto turned = static_cast<double>(wheel.isReversed ? -wheel.deltaY : wheel.deltaY);
    notYetScrolled += turned / wheelNotch * perNotch;
    const auto whole = std::trunc(notYetScrolled);
    notYetScrolled -= whole;
    const int before = amount();
    setValue(getValue() + whole, juce::sendNotificationSync);
    if (whole != 0)
        tellIfItStays(before);
}

bool MixerSlider::keyPressed(const juce::KeyPress& key)
{
    beforeMove();
    const int before = amount();
    const bool isForSlider = Slider::keyPressed(key);
    if (isForSlider)
        tellIfItStays(before);
    return isForSlider;
}

void MixerSlider::tellIfItStays(int before)
{
    if (amount() == before)
        onStay();
}

} // namespace iconsequence::mixer
