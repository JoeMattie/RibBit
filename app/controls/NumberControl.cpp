#include "NumberControl.h"
#include "ValueSlider.h"

namespace iconsequence {

namespace {
constexpr int mostDigits = 3;
constexpr int pauseAfterWheel = 500; // In milliseconds, as for the volumes.
} // namespace

NumberControl::NumberControl(const juce::String& name, const juce::String& explanation, Range rangeToUse,
                             juce::String (*format)(int))
    : range(rangeToUse),
      current(rangeToUse.usual),
      tooltip(format ? explanation
                     : explanation + ", from " + juce::String(range.lowest) + " to " + juce::String(range.highest))
{
    setName(name);
    if (format) {
        slider.textFromValueFunction = [format](double value) { return format(juce::roundToInt(value)); };
        number.setEditable(false);
    }
    setNeededFirst({});

    number.setTitle(name + " number");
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
            number.setText(slider.getTextFromValue(current), juce::dontSendNotification);
    };
    number.onTextChange = [this] { enterText(number.getText()); };
    addAndMakeVisible(number);

    slider.setTitle(name);
    slider.setRange(range.lowest, range.highest, 1);
    slider.setDoubleClickReturnValue(true, range.usual);
    slider.setMouseClickGrabsKeyboardFocus(false);
    slider.setScrollWheelEnabled(false); // So it comes to mouseWheelMove(), as it does from the number.
    slider.onValueChange = [this] { change(juce::roundToInt(slider.getValue())); };
    slider.onDragStart = [this] {
        endRunOfWheel();
        isHeld = true;
    };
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

NumberControl::~NumberControl() = default;

void NumberControl::setNeededFirst(const juce::String& what)
{
    if (footer) {
        footer->setNeededFirst(what);
        for (auto* part : footer->editor.getChildren())
            if (auto* step = dynamic_cast<ToolButton*>(part))
                step->setNeededFirst(what);
    }
    const auto hint = what.isEmpty() ? tooltip : tooltip + ". " + what;
    number.setTooltip(what.isEmpty() && !slider.textFromValueFunction ? hint + ". Click to type" : hint);
    slider.setTooltip(hint);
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
    if (footer)
        footer->repaint();
    if (!number.isBeingEdited())
        number.setText(slider.getTextFromValue(current), juce::dontSendNotification);
}

void NumberControl::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (event.originalComponent == this) { // Its name, above the number.
        Component::mouseWheelMove(event, wheel);
        return;
    }
    if (event.mods.isAnyMouseButtonDown() || wheel.isInertial || number.isBeingEdited())
        return;
    const int turned = notches.add(movementOverValue(wheel, event.mods), wheel.isSmooth);
    if (turned == 0)
        return;
    isHeld = true;
    slider.setValue(slider.getValue() + turned, juce::sendNotificationSync);
    isHeld = false;
    startTimer(pauseAfterWheel);
}

void NumberControl::endRunOfWheel()
{
    if (!isTimerRunning())
        return;
    stopTimer();
    if (onLetGo)
        onLetGo();
}

void NumberControl::forgetInput()
{
    constexpr bool dropsWhatIsTyped = true;
    number.hideEditor(dropsWhatIsTyped);
    if (footer)
        footer->finish();
    slider.endDrag();
    isHeld = false;
    endRunOfWheel();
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
    // A screen reader could open the field of a grey number.
    number.setEditable(isEnabled() && !slider.textFromValueFunction);
    // JUCE paints the number grey by itself, but not the slider.
    for (const int part : {juce::Slider::trackColourId, juce::Slider::thumbColourId})
        if (isEnabled())
            look::removeColour(slider, part);
        else
            look::setColour(slider, part, &look::Skin::outline);
    repaint();
}

void NumberControl::paint(juce::Graphics& g)
{
    if (footer)
        return;
    if (getWidth() < 2 * numberWidth) {
        g.setColour(look::colour::textQuiet.withMultipliedAlpha(isEnabled() ? 1.0f : 0.5f));
        g.setFont(look::font::label());
        g.drawFittedText(getName(), {2, 0, number.getX() - 3, number.getHeight()}, juce::Justification::centredLeft, 1);
        return;
    }
    paintName(g, getName(), number.getBounds(), isEnabled());
}

void NumberControl::resized()
{
    if (footer)
        return;
    auto area = getLocalBounds();
    if (getWidth() < 2 * numberWidth) {
        slider.setExplicitFocusOrder(1);
        number.setFont(look::font::label().boldened());
        auto caption = area.removeFromTop(getHeight() < look::size::touchTarget ? 14 : 20);
        number.setBounds(caption.removeFromRight(36));
        slider.setBounds(area);
        return;
    }
    number.setBounds(area.removeFromLeft(numberWidth).withTrimmedTop(captionHeight));
    slider.setBounds(area);
}

void NumberControl::paintName(juce::Graphics& g, const juce::String& name, juce::Rectangle<int> placeOfNumber,
                              bool canBeUsed)
{
    g.setColour(look::colour::textQuiet.withMultipliedAlpha(canBeUsed ? 1.0f : 0.5f)); // As JUCE does with the number.
    g.setFont(look::font::label());
    g.drawText(name, placeOfNumber.withY(0).withHeight(captionHeight), juce::Justification::centred, false);
}

} // namespace iconsequence
