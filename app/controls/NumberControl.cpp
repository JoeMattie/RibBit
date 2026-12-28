#include "NumberControl.h"

namespace iconsequence {

namespace {
constexpr int captionHeight = 16;
constexpr int mostDigits = 3;
} // namespace

NumberControl::NumberControl(const juce::String& name, const juce::String& explanation, Range rangeToUse)
    : range(rangeToUse), current(rangeToUse.usual)
{
    setName(name);
    const auto tooltip = explanation + ", from " + juce::String(range.lowest) + " to " + juce::String(range.highest);

    number.setTitle(name + " number");
    number.setTooltip(tooltip + ". Click to type");
    number.setFont(look::font::readout());
    number.setJustificationType(juce::Justification::centred);
    look::setColour(number, juce::Label::backgroundColourId, &look::Skin::page);
    look::setColour(number, juce::Label::outlineColourId, &look::Skin::outline);
    look::setColour(number, juce::Label::textWhenEditingColourId, &look::Skin::text);
    number.onEditorShow = [this] {
        if (auto* editor = number.getCurrentTextEditor()) {
            editor->setInputRestrictions(mostDigits, "0123456789");
            editor->setKeyboardType(juce::TextInputTarget::numericKeyboard);
            editor->setJustification(juce::Justification::centred);
            editor->selectAll();
        }
        textBeforeTyping = number.getText();
    };
    // A MIDI key can change the velocity meanwhile. If another number was typed, onTextChange comes next.
    number.onEditorHide = [this] {
        if (number.getText() == textBeforeTyping)
            number.setText(juce::String(current), juce::dontSendNotification);
    };
    number.onTextChange = [this] { enterText(number.getText()); };
    addAndMakeVisible(number);

    slider.setTitle(name);
    slider.setTooltip(tooltip);
    slider.setRange(range.lowest, range.highest, 1);
    slider.setDoubleClickReturnValue(true, range.usual);
    slider.setMouseClickGrabsKeyboardFocus(false);
    slider.onValueChange = [this] { change(juce::roundToInt(slider.getValue())); };
    slider.onDragStart = [this] { isHeld = true; };
    slider.onDragEnd = [this] {
        isHeld = false;
        if (onLetGo)
            onLetGo();
    };
    slider.onTakeBack = [this](double valueBefore) {
        const int before = juce::roundToInt(valueBefore);
        if (onTakeBack)
            onTakeBack(before);
        else
            change(before);
    };
    addAndMakeVisible(slider);

    show(current);
}

void NumberControl::show(int value)
{
    const int before = current;
    display(value);
    if (current != before)
        slider.setValueBeforeDrag(current);
}

void NumberControl::display(int value)
{
    current = juce::jlimit(range.lowest, range.highest, value);
    slider.setValue(current, juce::dontSendNotification);
    if (!number.isBeingEdited())
        number.setText(juce::String(current), juce::dontSendNotification);
}

void NumberControl::enterText(const juce::String& text)
{
    const auto digits = text.trim();
    if (digits.isNotEmpty() && digits.containsOnly("0123456789"))
        change(digits.getIntValue());
    show(current);
}

void NumberControl::change(int newValue)
{
    const int before = current;
    display(newValue);
    if (current != before && onChange)
        onChange(current);
}

void NumberControl::enablementChanged()
{
    constexpr bool dropsWhatIsTyped = true;
    if (!isEnabled())
        number.hideEditor(dropsWhatIsTyped);
    number.setEditable(isEnabled()); // A screen reader could open the field of a grey number.
    colourSlider();
    repaint();
}

void NumberControl::lookAndFeelChanged()
{
    colourSlider(); // The grey of the old skin would stay.
}

/// JUCE paints the number grey by itself while it cannot be used, but not the slider.
void NumberControl::colourSlider()
{
    for (const int part : {juce::Slider::trackColourId, juce::Slider::thumbColourId})
        if (isEnabled())
            slider.removeColour(part);
        else
            slider.setColour(part, look::colour::outline);
}

void NumberControl::paint(juce::Graphics& g)
{
    paintName(g, getName(), number.getBounds(), isEnabled());
}

void NumberControl::resized()
{
    place(getLocalBounds(), number, slider);
}

void NumberControl::paintName(juce::Graphics& g, const juce::String& name, juce::Rectangle<int> placeOfNumber,
                              bool canBeUsed)
{
    g.setColour(look::colour::textQuiet.withMultipliedAlpha(canBeUsed ? 1.0f : 0.5f)); // As JUCE does with the number.
    g.setFont(look::font::label());
    g.drawText(name, placeOfNumber.withY(0).withHeight(captionHeight), juce::Justification::centred, false);
}

void NumberControl::place(juce::Rectangle<int> area, juce::Component& numberToPlace, juce::Component& sliderToPlace)
{
    numberToPlace.setBounds(area.removeFromLeft(numberWidth).withTrimmedTop(captionHeight));
    sliderToPlace.setBounds(area);
}

} // namespace iconsequence
