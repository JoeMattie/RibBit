#include "MixerSlider.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

MixerSlider::MixerSlider(SliderStyle style, int amountPerNotch)
    : EscapableSlider(style, NoTextBox), perNotch(amountPerNotch)
{
    constexpr bool controlKeyChangesSpeed = false;
    setVelocityModeParameters(1.0, 1, 0.0, controlKeyChangesSpeed);
    onBringBack = [bringBack = onTakeBack](const ControlValue& own) { bringBack(std::get<double>(own)); };
    onTakeBack = [this, bringBack = onTakeBack](double valueBefore) {
        if (!isEnabled()) // A press on it begins no drag, so what is known here can be from an earlier one.
            return;
        if (noteToChange && std::holds_alternative<ArmedInput>(*noteToChange))
            return onCancelRecording();
        if (ownBeforeDrag)
            onBringBack(*ownBeforeDrag);
        else
            bringBack(valueBefore);
    };
}

bool MixerSlider::showInNote(bool isNowInNote, const std::optional<AutomationInput>& goesInto)
{
    const bool goesElsewhere = std::exchange(noteToChange, goesInto) != goesInto;
    if (goesElsewhere)
        endDrag();
    if (std::exchange(isChangedByNote, isNowInNote) != isNowInNote) {
        describe();
        repaint();
    }
    return goesElsewhere;
}

void MixerSlider::explain(const juce::String& text)
{
    explanation = text;
    describe();
}

void MixerSlider::describe()
{
    setTooltip(explanation + (isChangedByNote ? howToTakeOutOfNote : ""));
}

void MixerSlider::startedDragging()
{
    hand = keepStill();
    ownBeforeDrag.reset();
}

// Comes before onValueChange, so the song still has the amount from before.
void MixerSlider::valueChanged()
{
    if (hand && !ownBeforeDrag)
        ownBeforeDrag = ownValue();
}

void MixerSlider::showAmount(int amountToShow)
{
    const auto* armed = noteToChange ? std::get_if<ArmedInput>(&*noteToChange) : nullptr;
    if (armed && armed->follows && hand && !hasDragEnded())
        return;
    if (amountToShow != amount())
        endDrag();
    setValue(amountToShow, juce::dontSendNotification);
}

void MixerSlider::mouseDown(const juce::MouseEvent& event)
{
    if (isPressFromOther(event))
        return;
    lastDrag = event.position;
    slipped.reset();
    behind = 1;
    if (rightClick.uses(event))
        return endDrag();
    beforeMove();
    EscapableSlider::mouseDown(event);
}

std::optional<juce::Point<float>> MixerSlider::wayOf(juce::Point<float> moved, AfterTap afterTap)
{
    constexpr float catchUpWithin = 5.0f; // The cap goes twice as far as the hand there, and then exactly with it.
    const auto distance = moved.getDistanceFromOrigin();
    if (!slipped && distance < tapSlip)
        return {};
    if (!slipped)
        slipped = moved * (tapSlip / distance); // Also a fast first movement counts.
    if (afterTap == AfterTap::catchesUp)        // And stays there on the way back.
        behind = std::min(behind, std::max(0.0f, 1 - (distance - tapSlip) / catchUpWithin));
    return moved - *slipped * behind;
}

void MixerSlider::mouseDrag(const juce::MouseEvent& event)
{
    if (isFromOther(event) || std::exchange(lastDrag, event.position) == event.position)
        return; // A release where the last move ended is not another movement.
    beforeMove();
    const int before = amount();
    EscapableSlider::mouseDrag(event);
    if (!hasDragEnded() && !isFromOther(event))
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
    if (isFromOther(event) || rightClick.hasUsedPress() || !isEnabled())
        return;
    const int before = amount();
    EscapableSlider::mouseDoubleClick(event);
    if (amount() == before && before == juce::roundToInt(getDoubleClickReturnValue()))
        onSetAgain();
}

void MixerSlider::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (isWheelTaken(event, wheel))
        return;
    if (!isEnabled() || event.mods.isAnyMouseButtonDown() || wheel.isInertial)
        return;
    beforeMove();
    const int turned = notches.add(movementOverValue(wheel, event.mods), wheel.isSmooth);
    if (turned == 0)
        return;
    const int before = amount();
    const double steps = static_cast<double>(before) / perNotch;
    setValue(((turned > 0 ? std::floor(steps) : std::ceil(steps)) + turned) * perNotch, juce::sendNotificationSync);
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
    if (amount() == before && isEnabled())
        onStay();
}

} // namespace iconsequence::mixer
