#include "VolumeControl.h"

namespace iconsequence::mixer {

namespace {
constexpr int numberWidth = 35;
constexpr float digitsHeight = 14.0f; // The next larger ones have no room for 100%.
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

VolumeControl::VolumeControl(const juce::String& label, const juce::String& name, Volume usual,
                             VolumeFader::Appearance appearance)
    : VolumeControl(label, name, std::make_unique<VolumeFader>(usual, juce::Slider::LinearVertical, appearance))
{
    setTitle(label);
    number.setFont(look::font::heading().withHeight(digitsHeight));
    setFocusContainerType(FocusContainerType::focusContainer);
}

VolumeControl::VolumeControl(const juce::String& label, const juce::String& name, std::unique_ptr<VolumeSlider> toUse)
    : slider(std::move(toUse))
{
    setName(label);

    slider->setTitle(name);
    slider->rightClick.action = number.rightClick.action = [this] { return onRightClick(); };
    slider->onValueChange = [this] {
        showNumber();
        onChange(slider->volume());
    };
    slider->keepStill = [this] { return keepStill(); };
    slider->ownValue = [this] { return toStore(ownVolume()); };
    slider->onDragStart = [this] { onGrab(); };
    slider->beforeMove = [this] { beforeMove(); };
    slider->onDragEnd = [this] { onLetGo(); };
    slider->onSetAgain = [this] { onType(slider->volume()); };
    slider->onStay = [this] { onStay(slider->volume()); };
    slider->onTakeOutOfNote = [this] { onTakeOutOfNote(); };
    addAndMakeVisible(*slider);

    number.setTitle(name + " number");
    number.setFont(look::font::heading());
    number.setBorderSize(juce::BorderSize<int>{1});
    number.setJustificationType(juce::Justification::centred);
    number.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    number.setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    look::setColour(number, juce::Label::backgroundWhenEditingColourId, &look::Skin::page);
    look::setColour(number, juce::Label::outlineWhenEditingColourId, &look::Skin::outline);
    look::setColour(number, juce::Label::textWhenEditingColourId, &look::Skin::text);
    number.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    number.addMouseListener(&numberDrag, false);
    number.onEditorShow = [this] { editNumber(); };
    number.onEditorHide = [this] { handOnNumber.reset(); };
    number.onTextChange = [this] { useTypedNumber(); };
    addAndMakeVisible(number);
    explain(name);
    showNumber();
}

VolumeControl::~VolumeControl()
{
    number.removeMouseListener(&numberDrag);
}

float VolumeControl::meterLevel() const
{
    if (const auto* fader = dynamic_cast<const VolumeFader*>(slider.get()))
        return fader->level();
    return 0.0f;
}

juce::Rectangle<float> VolumeControl::holeBoundsInParent() const
{
    const auto* fader = dynamic_cast<const VolumeFader*>(slider.get());
    if (fader == nullptr || !fader->isRecessed())
        return {};
    return fader->holeBounds().translated(static_cast<float>(getX() + fader->getX()),
                                          static_cast<float>(getY() + fader->getY()));
}

void VolumeControl::setOnRimGlowChanged(std::function<void(juce::Rectangle<int>)> callback)
{
    if (auto* fader = dynamic_cast<VolumeFader*>(slider.get())) {
        if (!callback) {
            fader->onRimGlowChanged = nullptr;
            return;
        }
        fader->onRimGlowChanged = [this, fader, onChanged = std::move(callback)](juce::Rectangle<int> dirty) {
            onChanged(dirty.translated(getX() + fader->getX(), getY() + fader->getY()));
        };
    }
}

void VolumeControl::explain(const juce::String& what, const juce::String& note)
{
    const auto usualAmount = slider->getTextFromValue(slider->getDoubleClickReturnValue());
    const auto after = note.isEmpty() ? juce::String{" "} : " " + note + " ";
    slider->explain(what + ", from 0 to 100%." + after + "Double-click to return to " + usualAmount + ".");
    tooltipOfNumber = what + "." + after + "Drag up or down to change, or click to type a number from 0 to 100.";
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
    const bool wasInNote = slider->isInNote();
    if (slider->showInNote(isNowInNote, goesInto))
        forgetInput();
    if (wasInNote == isNowInNote)
        return;
    describe();
    repaint();
}

void VolumeControl::describe()
{
    number.setTooltip(tooltipOfNumber + (slider->isInNote() ? howToTakeOutOfNote : ""));
}

juce::Rectangle<int> VolumeControl::numberBoxBounds() const
{
    const auto area = number.getBounds();
    return area.getHeight() > 42 ? area.reduced(0, 1) : area;
}

void VolumeControl::paintOverChildren(juce::Graphics& g)
{
    if (slider->isInNote())
        look::drawInNote(g, numberBoxBounds(), 3.0f);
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

// The news of a change from elsewhere may still be on its way. The field is closed by now, so only the flag can tell
// that the amount, the note or the song is another one than what somebody meant.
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

void VolumeControl::NumberDrag::mouseDown(const juce::MouseEvent& event)
{
    if (event.originalComponent != &owner.number || owner.number.isBeingEdited() || event.mods.isPopupMenu() ||
        owner.number.rightClick.hasUsedPress() || dragSource)
        return;
    owner.slider->mouseDown(event.getEventRelativeTo(owner.slider.get()));
    dragSource = event.source; // Also when forgetInput() ran inside mouseDown().
}

void VolumeControl::NumberDrag::mouseDrag(const juce::MouseEvent& event)
{
    if (dragSource == event.source && event.originalComponent == &owner.number && !owner.number.isBeingEdited())
        owner.slider->mouseDrag(event.getEventRelativeTo(owner.slider.get()));
}

void VolumeControl::NumberDrag::mouseUp(const juce::MouseEvent& event)
{
    if (event.originalComponent != &owner.number || dragSource != event.source)
        return;
    dragSource.reset();
    owner.slider->mouseUp(event.getEventRelativeTo(owner.slider.get()));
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
    g.drawText(getName(), labelRow(), juce::Justification::centred, false);

    // Flush rounded % readout box matching the flat deck controls.
    const auto box = numberBoxBounds().toFloat();
    if (!box.isEmpty()) {
        g.setColour(look::colour::outline);
        g.fillRoundedRectangle(box, 3.0f);
        g.setColour(look::colour::page);
        g.fillRoundedRectangle(box.reduced(1.0f), 2.2f);
    }
}

void VolumeControl::resized()
{
    placeFader(0);
}

void VolumeControl::placeFader(int spaceUnderLabel)
{
    auto area = getLocalBounds().withTrimmedTop(labelHeight + spaceUnderLabel);
    area.removeFromRight(besideStrip);
    number.setBounds(area.removeFromRight(numberWidth).withHeight(look::size::touchTarget));
    const int faderHeight = std::max(look::size::touchTarget, area.getHeight() - 3);
    slider->setBounds(area.withHeight(faderHeight));
}

juce::Rectangle<int> VolumeControl::spaceUnderNumber() const
{
    return getLocalBounds().withLeft(number.getX()).withTop(number.getBottom());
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
