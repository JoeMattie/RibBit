#include "EffectMixBox.h"

#include "EffectNames.h"

#include <algorithm>

namespace iconsequence::mixer {

namespace {
constexpr int mixDragForWholeRange = 200;
constexpr int mixMostDigits = 3;
constexpr auto mixDigits = "0123456789";
constexpr int mixMargin = 6;
constexpr int mixAboveAndBelow = 4;
constexpr int mixHeightAbove = 15;

// Tracks whether a hand has typed into the field.
class TypedMixDigits final : public juce::TextEditor::LengthAndCharacterRestriction {
public:
    explicit TypedMixDigits(bool& toTell) : LengthAndCharacterRestriction(mixMostDigits, mixDigits), hasTyped(toTell) {}

    juce::String filterNewText(juce::TextEditor& editor, const juce::String& text) override
    {
        hasTyped = true;
        return LengthAndCharacterRestriction::filterNewText(editor, text);
    }

private:
    bool& hasTyped;
};
} // namespace

EffectMixBox::MixSlider::MixSlider() : MixerSlider(RotaryVerticalDrag, 1)
{
    setRange(EffectMix::lowest, EffectMix::highest, 1);
    setDoubleClickReturnValue(true, EffectMix::highest);
    setMouseDragSensitivity(mixDragForWholeRange);
    textFromValueFunction = [](double amount) { return juce::String(juce::roundToInt(amount)) + "%"; };
    showAmount(EffectMix::highest);
}

void EffectMixBox::MixSlider::mouseDrag(const juce::MouseEvent& event)
{
    if (isFromOther(event))
        return;
    if (const auto way = wayOf({0.0f, event.position.y - event.mouseDownPosition.y}, AfterTap::staysBehind))
        MixerSlider::mouseDrag(event.withNewPosition(event.mouseDownPosition + *way));
}

EffectMixBox::EffectMixBox()
{
    setWantsKeyboardFocus(true);
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    setTitle("Mix: 100%");

    slider.rightClick.action = number.rightClick.action = rightClick.action = [this] { return onRightClick(); };
    slider.onValueChange = [this] {
        showNumber();
        repaint();
        onChange(slider.amount());
    };
    slider.keepStill = [this] { return keepStill(); };
    slider.ownValue = [this] { return ControlValue{static_cast<double>(ownMix())}; };
    slider.onDragStart = [this] { onGrab(); };
    slider.beforeMove = [this] { beforeMove(); };
    slider.onDragEnd = [this] { onLetGo(); };
    slider.onSetAgain = [this] { onType(slider.amount()); };
    slider.onStay = [this] { onStay(slider.amount()); };
    slider.onCancelRecording = [this] { onCancelRecording(); };
    addChildComponent(slider);

    number.setTitle("Mix number");
    number.setFont(look::font::body().boldened());
    number.setBorderSize(juce::BorderSize<int>{0});
    number.setJustificationType(juce::Justification::centred);
    number.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    number.setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    look::setColour(number, juce::Label::textColourId, &look::Skin::text);
    look::setColour(number, juce::Label::backgroundWhenEditingColourId, &look::Skin::page);
    look::setColour(number, juce::Label::outlineWhenEditingColourId, &look::Skin::outline);
    look::setColour(number, juce::Label::textWhenEditingColourId, &look::Skin::text);
    number.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    number.addMouseListener(&numberDrag, false);
    number.onEditorShow = [this] { editNumber(); };
    number.onEditorHide = [this] {
        handOnNumber.reset();
        repaint();
    };
    number.onTextChange = [this] { useTypedNumber(); };
    addAndMakeVisible(number);
    showNumber();
}

EffectMixBox::~EffectMixBox()
{
    number.removeMouseListener(&numberDrag);
}

void EffectMixBox::show(const Song& song, int place)
{
    const auto& effect = effectIn(song, place);
    const auto value = rowMixOf(effect);
    const bool switchedTarget = shownSong != song.identity.value || shownPlace != place;
    shownSong = song.identity.value;
    shownPlace = place;
    if (switchedTarget)
        forgetInput();
    if (value) {
        if (*value != slider.amount())
            isInputOutdated = true;
        slider.showAmount(*value);
    }
    showNumber();
    const auto* kind = kindOf(effect);
    const juce::String detail = (std::holds_alternative<Compressor>(effect) || std::holds_alternative<Chorus>(effect))
                                    ? "Dry/wet blend, linked to the pedal's Mix slider. Drag up or down to change, or "
                                      "click to type a number from 0 to 100."
                                    : "Dry/wet blend, from 0 to 100%. Drag up or down to change, or click to type a "
                                      "number from 0 to 100.";
    tooltipText = tooltipAt(place, kind, detail);
    describe();
    repaint();
}

void EffectMixBox::showInNote(bool isNowInNote, const std::optional<AutomationInput>& goesInto)
{
    const bool wasInNote = slider.isInNote();
    if (slider.showInNote(isNowInNote, goesInto))
        forgetInput();
    if (wasInNote == isNowInNote)
        return;
    describe();
    repaint();
}

void EffectMixBox::forgetInput()
{
    isInputOutdated = true;
    slider.endDrag();
    number.hideEditor(true);
}

void EffectMixBox::describe()
{
    const auto tip = tooltipText + (slider.isInNote() ? howToTakeOutOfNote : "");
    setTooltip(tip);
    number.setTooltip(tip);
}

void EffectMixBox::showNumber()
{
    const auto text = slider.getTextFromValue(slider.getValue());
    setTitle("Mix: " + text);
    if (text != number.getText())
        number.setText(text, juce::dontSendNotification);
}

void EffectMixBox::editNumber()
{
    handOnNumber = keepStill();
    hasTyped = false;
    auto* editor = number.getCurrentTextEditor();
    editor->setInputFilter(new TypedMixDigits{hasTyped}, true);
    editor->setKeyboardType(juce::TextInputTarget::numericKeyboard);
    editor->setJustification(juce::Justification::centred);
    editor->setText(juce::String(slider.amount()), false);
    editor->selectAll();
}

bool EffectMixBox::isInputUpToDate()
{
    isInputOutdated = false;
    beforeMove();
    return !isInputOutdated;
}

void EffectMixBox::useTypedNumber()
{
    const auto typed = number.getText().trim();
    const int value = EffectMix::clamped(typed.getIntValue()).value();
    const bool isUpToDate = isInputUpToDate();
    const bool isAnother = value != slider.amount() || (hasTyped && value != ownMix());
    if (isUpToDate && typed.isNotEmpty() && typed.containsOnly(mixDigits) && isAnother) {
        slider.showAmount(value);
        onType(value);
    }
    showNumber();
    repaint();
}

void EffectMixBox::mouseDown(const juce::MouseEvent& event)
{
    if (number.isBeingEdited() || rightClick.uses(event) || event.mods.isPopupMenu() || boxDragSource)
        return;
    slider.mouseDown(event.getEventRelativeTo(&slider));
    boxDragSource = event.source;
}

void EffectMixBox::mouseDrag(const juce::MouseEvent& event)
{
    if (boxDragSource == event.source && !number.isBeingEdited())
        slider.mouseDrag(event.getEventRelativeTo(&slider));
}

void EffectMixBox::mouseUp(const juce::MouseEvent& event)
{
    if (boxDragSource != event.source)
        return;
    boxDragSource.reset();
    const bool wasClick = !event.mouseWasDraggedSinceMouseDown() && !slider.hasDragEnded();
    slider.mouseUp(event.getEventRelativeTo(&slider));
    if (wasClick && !rightClick.hasUsedPress() && !number.isBeingEdited())
        number.showEditor();
}

void EffectMixBox::NumberDrag::mouseDown(const juce::MouseEvent& event)
{
    if (event.originalComponent != &owner.number || owner.number.isBeingEdited() || event.mods.isPopupMenu() ||
        owner.number.rightClick.hasUsedPress() || dragSource)
        return;
    owner.slider.mouseDown(event.getEventRelativeTo(&owner.slider));
    dragSource = event.source;
}

void EffectMixBox::NumberDrag::mouseDrag(const juce::MouseEvent& event)
{
    if (dragSource == event.source && event.originalComponent == &owner.number && !owner.number.isBeingEdited())
        owner.slider.mouseDrag(event.getEventRelativeTo(&owner.slider));
}

void EffectMixBox::NumberDrag::mouseUp(const juce::MouseEvent& event)
{
    if (event.originalComponent != &owner.number || dragSource != event.source)
        return;
    dragSource.reset();
    owner.slider.mouseUp(event.getEventRelativeTo(&owner.slider));
}

void EffectMixBox::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (!number.isBeingEdited())
        slider.mouseWheelMove(event.getEventRelativeTo(&slider), wheel);
}

bool EffectMixBox::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::returnKey && !number.isBeingEdited()) {
        number.showEditor();
        return true;
    }
    return slider.keyPressed(key);
}

void EffectMixBox::paint(juce::Graphics& g)
{
    const bool isFocused = hasKeyboardFocus(false);
    const auto thickness = isFocused ? look::size::focusRing : 1.0f;
    const auto box = getLocalBounds().toFloat().reduced(thickness / 2);
    juce::Path shape;
    shape.addRoundedRectangle(box, look::size::corner);
    g.setColour(look::colour::page);
    g.fillPath(shape);

    if (slider.amount() > EffectMix::lowest) {
        const juce::Graphics::ScopedSaveState beforeClip{g};
        g.reduceClipRegion(shape);
        auto filled = box.withWidth(box.getWidth() * static_cast<float>(slider.valueToProportionOfLength(slider.getValue())));
        g.setColour(look::colour::boxFill);
        g.fillRect(filled);
        g.setColour(look::colour::active);
        g.fillRect(filled.removeFromBottom(2.0f));
    }

    const auto edge = isMouseOverOrDragging(true) ? look::colour::active : look::colour::outline;
    g.setColour(isFocused ? look::colour::focus : edge);
    g.strokePath(shape, juce::PathStrokeType{thickness});

    auto area = getLocalBounds().reduced(mixMargin, mixAboveAndBelow);
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    g.drawText("Mix", area.removeFromTop(mixHeightAbove), juce::Justification::centred, false);
}

void EffectMixBox::paintOverChildren(juce::Graphics& g)
{
    if (slider.isInNote())
        look::drawInNote(g, getLocalBounds());
}

void EffectMixBox::resized()
{
    slider.setBounds(getLocalBounds());
    auto area = getLocalBounds().reduced(mixMargin, mixAboveAndBelow);
    area.removeFromTop(mixHeightAbove);
    number.setBounds(area);
}

} // namespace iconsequence::mixer
