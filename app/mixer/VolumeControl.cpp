#include "VolumeControl.h"

namespace iconsequence::mixer {

namespace {
constexpr int faderWidth = VolumeControl::width - look::size::touchTarget;
constexpr int labelHeight = 17;
constexpr int mostDigits = 3;
constexpr auto digits = "0123456789";

// Says when a hand puts something into the field. The listeners of a field hear of it only later.
class TypedDigits final : public juce::TextEditor::LengthAndCharacterRestriction {
public:
    explicit TypedDigits(bool& toTell) : LengthAndCharacterRestriction(mostDigits, digits), hasTyped(toTell) {}

    juce::String filterNewText(juce::TextEditor& editor, const juce::String& text) override
    {
        hasTyped = true;
        return LengthAndCharacterRestriction::filterNewText(editor, text);
    }

private:
    bool& hasTyped;
};
} // namespace

VolumeControl::VolumeControl(const juce::String& label, const juce::String& name, Volume usual)
    : VolumeControl(label, name, std::make_unique<VolumeFader>(usual))
{
    setTitle(label);
    setFocusContainerType(FocusContainerType::focusContainer);
}

VolumeControl::VolumeControl(const juce::String& label, const juce::String& name, std::unique_ptr<VolumeSlider> toUse)
    : slider(std::move(toUse))
{
    setName(label);

    slider->setTitle(name);
    slider->rightClick.action = number.rightClick.action = [this] { return onRightClick(); };
    slider->onValueChange = [this] {
        if (handOnSlider && !ownBeforeDrag)
            ownBeforeDrag = ownVolume();
        showNumber();
        onChange(slider->volume());
    };
    slider->onDragStart = [this] {
        wasInNoteBeforeDrag = isInNote;
        handOnSlider = keepStill();
        ownBeforeDrag.reset();
        onGrab();
    };
    slider->beforeMove = [this] { beforeMove(); };
    slider->onDragEnd = [this] {
        handOnSlider.reset();
        onLetGo();
    };
    slider->onSetAgain = [this] { onType(slider->volume()); };
    slider->onStay = [this] { onStay(slider->volume()); };
    slider->onTakeBack = [this, bringBack = slider->onTakeBack](double valueBefore) {
        if (!isInputUpToDate())
            return;
        bringBack(ownBeforeDrag ? ownBeforeDrag->value() : valueBefore);
        if (!wasInNoteBeforeDrag)
            onTakeOutOfNote();
    };
    addAndMakeVisible(*slider);

    number.setTitle(name + " number");
    number.setFont(look::font::heading()); // The next larger one has no room for 100%.
    number.setBorderSize(juce::BorderSize<int>{1});
    number.setJustificationType(juce::Justification::centred);
    look::setColour(number, juce::Label::backgroundColourId, &look::Skin::page);
    look::setColour(number, juce::Label::outlineColourId, &look::Skin::outline);
    look::setColour(number, juce::Label::textWhenEditingColourId, &look::Skin::text);
    number.onEditorShow = [this] { editNumber(); };
    number.onEditorHide = [this] { handOnNumber.reset(); };
    number.onTextChange = [this] { useTypedNumber(); };
    addAndMakeVisible(number);
    explain(name);
    showNumber();
}

void VolumeControl::explain(const juce::String& what, const juce::String& note)
{
    const auto usualAmount = slider->getTextFromValue(slider->getDoubleClickReturnValue());
    const auto after = note.isEmpty() ? juce::String{" "} : " " + note + " ";
    tooltipOfSlider = what + ", from 0 to 100%." + after + "Double-click to return to " + usualAmount + ".";
    tooltipOfNumber = what + "." + after + "Click to type a number from 0 to 100.";
    describe();
}

void VolumeControl::show(Volume volume)
{
    if (volume != slider->volume())
        isInputOutdated = true;
    slider->show(volume);
    showNumber();
}

void VolumeControl::showInNote(bool isNowInNote, const std::optional<AutomationNoteAt>& goesInto)
{
    if (std::exchange(noteToChange, goesInto) != goesInto)
        forgetInput();
    if (std::exchange(isInNote, isNowInNote) == isNowInNote)
        return;
    slider->showInNote(isInNote);
    describe();
    repaint();
}

void VolumeControl::describe()
{
    const auto* more = isInNote ? howToTakeOutOfNote : "";
    slider->setTooltip(tooltipOfSlider + more);
    number.setTooltip(tooltipOfNumber + more);
}

void VolumeControl::paintOverChildren(juce::Graphics& g)
{
    if (isInNote)
        look::drawInNote(g, number.getBounds());
}

void VolumeControl::forgetInput()
{
    isInputOutdated = true;
    slider->endDrag();
    number.hideEditor(true);
}

// Another amount closes the field for typing. What stands there was meant for the amount before.
void VolumeControl::showNumber()
{
    const auto amount = slider->getTextFromValue(slider->getValue());
    if (amount != number.getText())
        number.setText(amount, juce::dontSendNotification);
}

void VolumeControl::editNumber()
{
    handOnNumber = keepStill();
    hasTyped = false;
    auto* editor = number.getCurrentTextEditor();
    editor->setInputFilter(new TypedDigits{hasTyped}, true);
    editor->setKeyboardType(juce::TextInputTarget::numericKeyboard);
    editor->setJustification(juce::Justification::centred);
    editor->setText(juce::String(slider->volume().value()), false);
    editor->selectAll();
}

// The news of a change from elsewhere may still be on its way. The drag is over by now, or the field is closed, so only
// the flag can tell that the amount, the note or the song is another one than what somebody meant.
bool VolumeControl::isInputUpToDate()
{
    isInputOutdated = false;
    beforeMove();
    return !isInputOutdated;
}

// Anything that is not a number changes nothing.
void VolumeControl::useTypedNumber()
{
    const auto typed = number.getText().trim();
    const auto volume = Volume::clamped(typed.getIntValue());
    const bool isUpToDate = isInputUpToDate();
    const bool isAnother = volume != slider->volume() || (hasTyped && volume != ownVolume());
    if (isUpToDate && typed.isNotEmpty() && typed.containsOnly(digits) && isAnother) {
        slider->show(volume);
        onType(volume);
    }
    showNumber();
}

// The wheel comes here from the digits. They turn the slider, but not while somebody types there.
void VolumeControl::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (event.originalComponent != &number && !number.isParentOf(event.originalComponent))
        Component::mouseWheelMove(event, wheel);
    else if (!number.isBeingEdited())
        slider->mouseWheelMove(event.getEventRelativeTo(slider.get()), wheel);
}

void VolumeControl::paint(juce::Graphics& g)
{
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    g.drawText(getName(), labelRow(), juce::Justification::centredRight, false);
}

void VolumeControl::resized()
{
    placeFader(0);
}

void VolumeControl::placeFader(int spaceUnderLabel)
{
    auto area = getLocalBounds().withTrimmedTop(labelHeight + spaceUnderLabel);
    slider->setBounds(area.removeFromLeft(faderWidth));
    number.setBounds(area.removeFromRight(look::size::touchTarget).withHeight(look::size::touchTarget));
}

juce::Rectangle<int> VolumeControl::spaceUnderNumber() const
{
    return number.getBounds().withTop(number.getBottom()).withBottom(getHeight());
}

juce::Rectangle<int> VolumeControl::labelRow() const
{
    return getLocalBounds().withY(labelTop).withHeight(labelHeight);
}

void VolumeControl::placeLabel(int top)
{
    if (std::exchange(labelTop, top) != top)
        repaint();
}

} // namespace iconsequence::mixer
