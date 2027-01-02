#include "VolumeControl.h"

namespace iconsequence::mixer {

namespace {
constexpr int sideSplitX = 23; // Left flank hit column width; wide fader occupies x = 23..width.
constexpr float digitsHeight = 10.4f;
constexpr int labelHeight = 17;
constexpr int mostDigits = 3;
constexpr auto digits = "0123456789";

// Says when a hand puts something into the field. The listeners of a field hear of it only later.
class TypedDigits final : public juce::TextEditor::LengthAndCharacterRestriction {
public:
    explicit TypedDigits(bool& toTell) : LengthAndCharacterRestriction(mostDigits, digits), hasTyped(toTell) {}

    juce::String filterNewText(juce::TextEditor& editor, const juce::String& text) override
    {
        const auto accepted = LengthAndCharacterRestriction::filterNewText(editor, text);
        // JUCE replaces the selection even when the filter rejects the entire input.
        if (text.isNotEmpty() && accepted.isEmpty())
            return editor.getHighlightedText();
        hasTyped = hasTyped || accepted.isNotEmpty();
        return accepted;
    }

private:
    bool& hasTyped;
};
} // namespace

VolumeControl::VolumeControl(const juce::String& label, const juce::String& name, Volume usual,
                             RaisedDeck::ChannelSlot slot)
    : VolumeControl(label, name,
                    std::make_unique<VolumeFader>(usual, juce::Slider::LinearVertical,
                                                  VolumeFader::Appearance::raisedDeck),
                    slot)
{
    setTitle(label);
    number.setFont(look::font::heading().withHeight(digitsHeight).boldened());
    setFocusContainerType(FocusContainerType::focusContainer);
}

VolumeControl::VolumeControl(const juce::String& label, const juce::String& name, std::unique_ptr<VolumeSlider> toUse,
                             RaisedDeck::ChannelSlot slot)
    : slider(std::move(toUse)), channelSlot(slot)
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
    slider->onCancelRecording = [this] { onCancelRecording(); };
    addAndMakeVisible(*slider);

    number.setTitle(name + " number");
    number.setFont(look::font::heading().withHeight(digitsHeight).boldened());
    number.setBorderSize(juce::BorderSize<int>{1});
    number.setJustificationType(juce::Justification::centred);
    // Digits are drawn sheared inside the angled dark frosted-glass pocket by paint(); Label draws only when editing.
    number.setColour(juce::Label::textColourId, juce::Colours::transparentBlack);
    number.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    number.setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    look::setColour(number, juce::Label::backgroundWhenEditingColourId, &look::Skin::page);
    look::setColour(number, juce::Label::outlineWhenEditingColourId, &look::Skin::outline);
    look::setColour(number, juce::Label::textWhenEditingColourId, &look::Skin::text);
    number.setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    number.addMouseListener(&numberDrag, false);
    number.onEditorShow = [this] {
        editNumber();
        repaint(number.getBounds());
    };
    number.onEditorHide = [this] {
        finishEditingNumber();
        repaint(number.getBounds());
    };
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

juce::Rectangle<float> VolumeControl::faderFrameInParent() const
{
    const auto* fader = dynamic_cast<const VolumeFader*>(slider.get());
    if (fader == nullptr || !fader->isRaised())
        return {};
    return fader->frameBounds().translated(static_cast<float>(getX() + fader->getX()),
                                           static_cast<float>(getY() + fader->getY()));
}

juce::Range<float> VolumeControl::plateVerticalInParent() const
{
    const float top = static_cast<float>(getY()) + plateTopInStrip;
    return {top, top + plateHeightInStrip};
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

void VolumeControl::showInNote(bool isNowInNote, const std::optional<AutomationInput>& goesInto)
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

void VolumeControl::paintOverChildren(juce::Graphics& g)
{
    if (slider->isVisible() && slider->isInNote())
        RaisedDeck::paintSideInNoteOutline(g, flankInStrip(), RaisedDeck::pctV0Rel, RaisedDeck::pctV1Rel);
}

void VolumeControl::forgetInput()
{
    isInputOutdated = true;
    editorDiscarded = true;
    slider->endDrag();
    number.hideEditor(true);
}

// Number-only volume readout (no % sign).
void VolumeControl::showNumber()
{
    const auto amount = juce::String(slider->volume().value());
    if (amount != number.getText()) {
        number.setText(amount, juce::dontSendNotification);
        repaint(number.getBounds());
    }
}

void VolumeControl::editNumber()
{
    handOnNumber = keepStill();
    hasTyped = false;
    editorDiscarded = false;
    auto* editor = number.getCurrentTextEditor();
    activeEditor = editor;
    editor->addKeyListener(&escapeWatcher);
    editor->setInputFilter(new TypedDigits{hasTyped}, true);
    editor->setKeyboardType(juce::TextInputTarget::numericKeyboard);
    editor->setJustification(juce::Justification::centred);
    editor->setText(juce::String(slider->volume().value()), false);
    editor->selectAll();
}

// Because the label shows digits only (no % sign), typing the same number that automation currently shows leaves the
// label text unchanged and juce::Label::hideEditor(false) skips onTextChange. Commit it explicitly here when the user
// typed and did not discard via Escape or forgetInput().
void VolumeControl::finishEditingNumber()
{
    auto* editor = activeEditor.getComponent();
    if (editor != nullptr)
        editor->removeKeyListener(&escapeWatcher);
    const bool commitSameDigits = !editorDiscarded && hasTyped && editor != nullptr &&
                                  editor->getText() == number.getText() &&
                                  number.getText() == juce::String(slider->volume().value());
    activeEditor = nullptr;
    handOnNumber.reset();
    if (commitSameDigits)
        useTypedNumber();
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

int VolumeControl::sideColumnWidth() const
{
    return getWidth() >= 48 ? sideSplitX : std::max(14, getWidth() * sideSplitX / 55);
}

RaisedDeck::FlankGeometry VolumeControl::flankInStrip() const
{
    const float wScale = getWidth() >= 48 ? 1.0f : static_cast<float>(getWidth()) / 55.0f;
    return {.xa = RaisedDeck::sideLeftInStrip(channelSlot) * wScale,
            .xb = RaisedDeck::sideRightInStrip(channelSlot) * wScale,
            .plateTop = plateTopInStrip,
            .plateH = plateHeightInStrip};
}

void VolumeControl::paint(juce::Graphics& g)
{
    if (const auto row = labelRow(); g.clipRegionIntersects(row)) {
        g.setColour(look::colour::text);
        const auto font = look::font::heading();
        g.setFont(font.withHeight(std::min(font.getHeight(), static_cast<float>(row.getHeight()))));
        g.drawText(getName(), row, juce::Justification::centred, false);
    }

    if (plateHeightInStrip > 0.0f)
        RaisedDeck::paintNumberReadout(g, flankInStrip(), number.getText(), number.isBeingEdited());
}

void VolumeControl::showParts(bool compact, bool faders)
{
    isCompact = compact;
    slider->setVisible(faders);
    number.setVisible(faders);
    resized();
}

void VolumeControl::resized()
{
    placeFader(0, false);
}

void VolumeControl::placeFader(int spaceUnderLabel, bool hasSwitches)
{
    if (!slider->isVisible()) {
        plateHeightInStrip = 0;
        return;
    }
    if (isCompact)
        spaceUnderLabel = labelHeight;
    if (spaceUnderLabel > 0) {
        plateTopInStrip = static_cast<float>(spaceUnderLabel + 4);
        // The strip ends 2u above the board's bottom rim so the hand-painted bottom bezel spans to the board edge.
        plateHeightInStrip = std::max(40.0f, static_cast<float>(getHeight() + 2) - plateTopInStrip);
    } else {
        plateTopInStrip = static_cast<float>(labelHeight);
        plateHeightInStrip = std::max(40.0f, static_cast<float>(getHeight()) - plateTopInStrip);
    }

    const float hScale = plateHeightInStrip / RaisedDeck::plateAppH;
    const float wScale = getWidth() >= 48 ? 1.0f : static_cast<float>(getWidth()) / 55.0f;
    const int splitX = sideColumnWidth();

    const int faderTop =
        std::max(labelHeight, juce::roundToInt(plateTopInStrip + RaisedDeck::faderFrameTopFrac * plateHeightInStrip -
                                               2.8f * hScale));
    const int faderBot =
        std::min(getHeight(), juce::roundToInt(plateTopInStrip + RaisedDeck::faderFrameBotFrac * plateHeightInStrip +
                                               2.5f * hScale));
    const int faderH = std::max(look::size::touchTarget, faderBot - faderTop);
    slider->setBounds(splitX, faderTop, std::max(1, getWidth() - splitX), faderH);

    if (auto* fader = dynamic_cast<VolumeFader*>(slider.get())) {
        const float frameLeft = RaisedDeck::faderLeftInStrip(channelSlot) * wScale - static_cast<float>(splitX);
        const float frameTop =
            plateTopInStrip + RaisedDeck::faderFrameTopFrac * plateHeightInStrip - static_cast<float>(faderTop);
        const float frameW = RaisedDeck::faderWidth * wScale;
        const float frameH = (RaisedDeck::faderFrameBotFrac - RaisedDeck::faderFrameTopFrac) * plateHeightInStrip;
        fader->setRaisedFrame({frameLeft, frameTop, frameW, frameH});
    }

    if (hasSwitches) {
        const int muteTop = juce::roundToInt(plateTopInStrip + RaisedDeck::muteV0Rel * hScale);
        const int numTop = std::max(spaceUnderLabel + 8, muteTop - look::size::touchTarget);
        number.setBounds(0, numTop, splitX, std::max(24, muteTop - numTop));
    } else {
        number.setBounds(0, faderTop, splitX, std::min(look::size::touchTarget, std::max(24, getHeight() - faderTop)));
    }

    // Center the inline TextEditor neatly over the painted number pocket while keeping the full touch target clickable.
    const auto pctBand = flankInStrip().bandBounds(RaisedDeck::pctV0Rel, RaisedDeck::pctV1Rel);
    const int topPad = std::max(0, juce::roundToInt(pctBand.getY()) - number.getY());
    const int botPad = std::max(0, number.getBottom() - juce::roundToInt(pctBand.getBottom()));
    const int maxPad = std::max(0, number.getHeight() - 20);
    const int clampedTop = std::min(topPad, maxPad);
    const int clampedBot = std::min(botPad, maxPad - clampedTop);
    number.setBorderSize({clampedTop, 1, clampedBot, 1});
}

juce::Rectangle<int> VolumeControl::labelRow() const
{
    const int top = isCompact ? 0 : labelTop;
    const int room = static_cast<int>(plateTopInStrip) - top;
    return getLocalBounds().withY(top).withHeight(room > 0 ? std::min(room, labelHeight) : labelHeight);
}

void VolumeControl::placeLabel(int top)
{
    if (std::exchange(labelTop, top) != top)
        repaint();
}

} // namespace iconsequence::mixer
