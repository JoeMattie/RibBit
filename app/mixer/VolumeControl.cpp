#include "VolumeControl.h"

namespace iconsequence::mixer {

namespace {
constexpr int faderWidth = VolumeControl::width - look::size::touchTarget;
constexpr int labelHeight = 17;
constexpr auto digits = "0123456789";
} // namespace

VolumeControl::VolumeControl(const juce::String& label, const juce::String& name, Volume usual) : fader(usual)
{
    setName(label);
    setTitle(label);
    setFocusContainerType(FocusContainerType::focusContainer);

    const auto usualAmount = juce::String(usual.value()) + "%";
    fader.setTitle(name);
    fader.setTooltip(name + ", from 0 to 100%. Double-click to return to " + usualAmount + ".");
    fader.onValueChange = [this] {
        showNumber();
        onChange(fader.volume());
    };
    fader.onDragStart = [this] { onGrab(); };
    fader.beforeMove = [this] { beforeMove(); };
    fader.onDragEnd = [this] { onLetGo(); };
    addAndMakeVisible(fader);

    number.setTitle(name + " number");
    number.setTooltip(name + ". Click to type a number from 0 to 100.");
    number.setFont(look::font::heading()); // The next larger one has no room for 100%.
    number.setBorderSize(juce::BorderSize<int>{1});
    number.setJustificationType(juce::Justification::centred);
    number.setColour(juce::Label::backgroundColourId, look::colour::page);
    number.setColour(juce::Label::outlineColourId, look::colour::outline);
    number.setColour(juce::Label::textWhenEditingColourId, look::colour::text);
    number.onEditorShow = [this] { editNumber(); };
    number.onTextChange = [this] { useTypedNumber(); };
    addAndMakeVisible(number);
    showNumber();
}

void VolumeControl::show(Volume volume)
{
    if (volume != fader.volume())
        isNumberOutdated = true;
    fader.show(volume);
    showNumber();
}

void VolumeControl::forgetInput()
{
    isNumberOutdated = true;
    fader.endDrag();
    number.hideEditor(true);
}

// Another amount closes the field for typing. What stands there was meant for the amount before.
void VolumeControl::showNumber()
{
    const auto amount = fader.getTextFromValue(fader.getValue());
    if (amount != number.getText())
        number.setText(amount, juce::dontSendNotification);
}

void VolumeControl::editNumber()
{
    constexpr int mostDigits = 3;
    auto* editor = number.getCurrentTextEditor();
    editor->setInputRestrictions(mostDigits, digits);
    editor->setKeyboardType(juce::TextInputTarget::numericKeyboard);
    editor->setJustification(juce::Justification::centred);
    editor->setText(juce::String(fader.volume().value()), false);
    editor->selectAll();
}

// Anything that is not a number changes nothing.
void VolumeControl::useTypedNumber()
{
    const auto typed = number.getText().trim();
    const auto volume = Volume::clamped(typed.getIntValue());
    isNumberOutdated = false;
    beforeMove(); // The field is closed by now, so only the flag can tell that the amount or the song changed.
    if (!isNumberOutdated && typed.isNotEmpty() && typed.containsOnly(digits) && volume != fader.volume()) {
        fader.show(volume);
        onType(volume);
    }
    showNumber();
}

void VolumeControl::paint(juce::Graphics& g)
{
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    g.drawText(getName(), getLocalBounds().removeFromTop(labelHeight), juce::Justification::centredRight, false);
}

void VolumeControl::resized()
{
    auto area = getLocalBounds().withTrimmedTop(labelHeight);
    fader.setBounds(area.removeFromLeft(faderWidth));
    number.setBounds(area.removeFromRight(look::size::touchTarget).withHeight(look::size::touchTarget));
}

juce::Rectangle<int> VolumeControl::spaceUnderNumber() const
{
    return number.getBounds().withTop(number.getBottom()).withBottom(getHeight());
}

juce::Rectangle<int> VolumeControl::spaceAboveFader() const
{
    return fader.getBounds().withTop(0).withBottom(fader.getY());
}

} // namespace iconsequence::mixer
