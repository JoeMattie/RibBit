#include "MixerSlider.h"

#include <cmath>

namespace iconsequence::mixer {

MixerSlider::MixerSlider(SliderStyle style, int amountPerNotch)
    : EscapableSlider(style, NoTextBox), perNotch(amountPerNotch)
{
    constexpr bool controlKeyChangesSpeed = false;
    setVelocityModeParameters(1.0, 1, 0.0, controlKeyChangesSpeed);
    onTakeBack = [this, bringBack = onTakeBack](double valueBefore) {
        if (!isInputUpToDate())
            return;
        bringBack(ownBeforeDrag.value_or(juce::roundToInt(valueBefore)));
        if (!wasInNoteBeforeDrag)
            onTakeOutOfNote();
    };
}

bool MixerSlider::showInNote(bool isNowInNote, const std::optional<AutomationNoteAt>& goesInto)
{
    const bool goesElsewhere = std::exchange(noteToChange, goesInto) != goesInto;
    if (goesElsewhere)
        forgetInput();
    if (std::exchange(isChangedByNote, isNowInNote) != isNowInNote) {
        describe();
        repaint();
    }
    return goesElsewhere;
}

void MixerSlider::forgetInput()
{
    isInputOutdated = true;
    endDrag();
}

bool MixerSlider::isInputUpToDate()
{
    isInputOutdated = false;
    beforeMove();
    return !isInputOutdated;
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
    wasInNoteBeforeDrag = isChangedByNote;
    hand = keepStill();
    ownBeforeDrag.reset();
}

// Comes before onValueChange, so the song still has the amount from before.
void MixerSlider::valueChanged()
{
    if (hand && !ownBeforeDrag)
        ownBeforeDrag = ownAmount();
}

void MixerSlider::showAmount(int amountToShow)
{
    if (amountToShow != amount())
        forgetInput();
    setValue(amountToShow, juce::dontSendNotification);
}

void MixerSlider::mouseDown(const juce::MouseEvent& event)
{
    if (rightClick.uses(event))
        return endDrag();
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
    if (rightClick.hasUsedPress() || !isEnabled())
        return;
    const int before = amount();
    EscapableSlider::mouseDoubleClick(event);
    if (amount() == before && before == juce::roundToInt(getDoubleClickReturnValue()))
        onSetAgain();
}

void MixerSlider::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (leavesWheel(event, wheel))
        return Component::mouseWheelMove(event, wheel); // On to what is around it.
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
