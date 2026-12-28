#include "EscapableSlider.h"

namespace iconsequence {

void EscapableSlider::mouseDown(const juce::MouseEvent& event)
{
    if (isPressFromOther(event))
        return;
    holder = event.source;
    isHeld = true;
    isDragOver = false;
    valueBeforeDrag = getValue();
    escape.pressed();
    Slider::mouseDown(event);
}

void EscapableSlider::mouseDrag(const juce::MouseEvent& event)
{
    if (!isDragOver && !isFromOther(event))
        Slider::mouseDrag(event);
}

void EscapableSlider::mouseUp(const juce::MouseEvent& event)
{
    if (isFromOther(event))
        return;
    isHeld = false;
    escape.released();
    Slider::mouseUp(event);
}

// JUCE calls this on the second release.
void EscapableSlider::mouseDoubleClick(const juce::MouseEvent& event)
{
    if (!isDragOver && !isFromOther(event))
        Slider::mouseDoubleClick(event);
}

void EscapableSlider::takeBack()
{
    if (!isDragOver)
        beforeTakeBack();
    if (!std::exchange(isDragOver, true))
        onTakeBack(valueBeforeDrag);
}

} // namespace iconsequence
