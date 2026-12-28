#include "SliderBox.h"

#include <algorithm>

namespace iconsequence::mixer {

namespace {
constexpr int besideText = 6;

// The whole range is this long for a hand, except where there are so few amounts that each would take too long.
constexpr int dragForWholeRange = 200;
constexpr int longestDragForOneAmount = 12;

// Of a zero that is only a hint. It can still be read in every skin.
constexpr float faint = 0.8f;
} // namespace

SliderBox::SliderBox(const juce::String& labelToShow, const Range& range, std::function<juce::String(int)> textOf)
    : MixerSlider(RotaryHorizontalVerticalDrag, range.perNotch), label(labelToShow)
{
    setRange(range.lowest, range.highest, 1);
    setSkewFactor(range.skew);
    setDoubleClickReturnValue(true, range.usual);
    setMouseDragSensitivity(std::min(dragForWholeRange, longestDragForOneAmount * (range.highest - range.lowest)));
    setMouseCursor(juce::MouseCursor::UpDownLeftRightResizeCursor);
    setWantsKeyboardFocus(true);
    setRepaintsOnMouseActivity(true);
    textFromValueFunction = [this, text = std::move(textOf)](double value) {
        const int shown = juce::roundToInt(value);
        return exactText.isNotEmpty() && shown == exactAmount ? exactText : text(shown);
    };
    showAmount(range.usual);
}

void SliderBox::showExactly(const juce::String& text)
{
    const bool wasSame = std::exchange(exactAmount, amount()) == amount() && exactText == text;
    exactText = text;
    if (!wasSame)
        repaint();
}

void SliderBox::showZero(bool isShown)
{
    if (std::exchange(saysZero, isShown) != isShown && label.isEmpty() && amount() == 0)
        repaint();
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

    const bool isOnlyHint = label.isEmpty() && amount() == 0;
    if (isOnlyHint && !saysZero)
        return;
    const auto inside = getLocalBounds().reduced(besideText, 0);
    g.setColour(isOnlyHint ? look::colour::textQuiet.withAlpha(faint) : look::colour::text);
    g.setFont(look::font::label());
    if (label.isNotEmpty())
        g.drawText(label, inside, juce::Justification::centredLeft, false);
    if (!isOnlyHint)
        g.setFont(look::font::heading());
    g.drawText(getTextFromValue(getValue()), inside, juce::Justification::centredRight, false);
}

void SliderBox::paintOverChildren(juce::Graphics& g)
{
    if (isInNote())
        look::drawInNote(g, getLocalBounds());
}

} // namespace iconsequence::mixer
