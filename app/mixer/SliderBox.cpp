#include "SliderBox.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr int besideText = 6;

// The whole range is this long for a hand, except where there are so few amounts that each would take too long.
constexpr int dragForWholeRange = 200;
constexpr int longestDragForOneAmount = 12;

int twentiethOf(const SliderBox::Range& range)
{
    return std::max(1, (range.highest - range.lowest) / 20);
}
} // namespace

SliderBox::SliderBox(const juce::String& labelToShow, const Range& range, std::function<juce::String(int)> textOf)
    : MixerSlider(RotaryHorizontalVerticalDrag), label(labelToShow), forTwoNotches(twentiethOf(range))
{
    setRange(range.lowest, range.highest, 1);
    setDoubleClickReturnValue(true, range.usual);
    setMouseDragSensitivity(std::min(dragForWholeRange, longestDragForOneAmount * (range.highest - range.lowest)));
    setMouseCursor(juce::MouseCursor::UpDownLeftRightResizeCursor);
    setWantsKeyboardFocus(true);
    setRepaintsOnMouseActivity(true);
    textFromValueFunction = [text = std::move(textOf)](double value) { return text(juce::roundToInt(value)); };
    showAmount(range.usual);
}

void SliderBox::mouseDown(const juce::MouseEvent& event)
{
    if (isPressFromOther(event))
        return;
    isMoving = false;
    slipped = {};
    MixerSlider::mouseDown(event);
}

void SliderBox::mouseDrag(const juce::MouseEvent& event)
{
    if (isFromOther(event))
        return;
    const auto moved = event.position - event.mouseDownPosition;
    const auto distance = moved.getDistanceFromOrigin();
    if (!isMoving && distance < tapSlip)
        return;
    if (!std::exchange(isMoving, true))
        slipped = moved * (tapSlip / distance); // Without a jump, and also a fast first movement counts.
    MixerSlider::mouseDrag(event.withNewPosition(event.position - slipped));
}

int SliderBox::changeByWheel(float turned, bool)
{
    constexpr double twoNotches = 120.0 / 256.0; // On Windows, as JUCE reports them.
    notYetScrolled += static_cast<double>(turned) / twoNotches * forTwoNotches;
    const auto whole = std::trunc(notYetScrolled);
    notYetScrolled -= whole;
    return static_cast<int>(whole);
}

void SliderBox::enablementChanged()
{
    MixerSlider::enablementChanged();
    setAlpha(isEnabled() ? 1.0f : 0.5f);
}

void SliderBox::paint(juce::Graphics& g)
{
    const bool isFocused = hasKeyboardFocus(false);
    const auto thickness = isFocused ? look::size::focusRing : 1.0f;
    const auto box = getLocalBounds().toFloat().reduced(thickness / 2);
    juce::Path shape;
    shape.addRoundedRectangle(box, look::size::corner / 2);
    g.setColour(look::colour::page);
    g.fillPath(shape);

    if (amount() > juce::roundToInt(getMinimum())) {
        const juce::Graphics::ScopedSaveState beforeClip{g};
        g.reduceClipRegion(shape);
        auto filled = box.withWidth(box.getWidth() * static_cast<float>(valueToProportionOfLength(getValue())));
        g.setColour(look::colour::boxFill);
        g.fillRect(filled);
        g.setColour(look::colour::active);
        g.fillRect(filled.removeFromBottom(2.0f)); // At the end of the filled part, it would run through the text.
    }

    const auto edge = isEnabled() && isMouseOverOrDragging() ? look::colour::outline : look::colour::divider;
    g.setColour(isFocused ? look::colour::focus : edge);
    g.strokePath(shape, juce::PathStrokeType{thickness});

    const auto inside = getLocalBounds().reduced(besideText, 0);
    g.setColour(look::colour::text);
    if (label.isNotEmpty()) {
        g.setFont(look::font::label());
        g.drawText(label, inside, juce::Justification::centredLeft, false);
    } else if (amount() == 0) {
        return;
    }
    g.setFont(look::font::heading());
    g.drawText(getTextFromValue(getValue()), inside, juce::Justification::centredRight, false);
}

} // namespace iconsequence::mixer
