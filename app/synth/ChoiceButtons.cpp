#include "ChoiceButtons.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr int choiceGap = 4;
constexpr int choiceMargin = 3;
constexpr float presetDotSize = 6.0f;
constexpr float sizeOfPlus = 13.0f;
constexpr float thicknessOfPlus = 2.0f;
constexpr int anyRadioGroup = 1; // Only tells screen readers that one of the buttons is on at a time.
} // namespace

class ChoiceButtons::ChoiceButton final : public juce::Button {
public:
    ChoiceButton(ChoiceButtons& ownerToUse, int choiceToShow)
        : Button(juce::String{}), owner(ownerToUse), choice(choiceToShow)
    {
        setWantsKeyboardFocus(false); // The arrow keys walk through all of them, as one control.
        setRadioGroupId(anyRadioGroup, juce::dontSendNotification);
        onClick = [this] {
            const auto sound = std::exchange(pressedSound, std::nullopt);
            const auto* list = findParentComponentOfClass<juce::Viewport>();
            if (list != nullptr && list->isCurrentlyScrollingOnDrag())
                return;
            if (sound && !owner.instrument.isStillOn(sound)) {
                owner.refresh();
                return;
            }
            owner.instrument.set(owner.info, choice);
            owner.refresh();
            owner.onChoose();
        };
    }

    void showName(const juce::String& name)
    {
        if (name == getButtonText())
            return;
        setButtonText(name);
        setTitle(toText(owner.info.group) + " " + name);
        setTooltip(name + ". " + owner.getDescription());
    }

    void showAsPreset(bool shouldShow)
    {
        if (std::exchange(isPreset, shouldShow) != shouldShow)
            repaint();
    }

    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        const auto isOn = getToggleState();
        getLookAndFeel().drawButtonBackground(g, *this, isOn ? look::colour::active : look::colour::control, isHovered,
                                              isPressed);
        const auto ink = isOn ? look::colour::textOnActive : look::colour::text;
        g.setColour(ink.withMultipliedAlpha(isEnabled() ? 1.0f : 0.6f));

        auto area = getLocalBounds().reduced(choiceMargin);
        g.setFont(look::font::label());
        if (owner.drawPicture) {
            const auto text = area.removeFromBottom(juce::roundToInt(look::font::label().getHeight()));
            owner.drawPicture(g, choice, area.reduced(choiceMargin).toFloat());
            g.drawFittedText(getButtonText(), text, juce::Justification::centred, 1);
        } else {
            g.drawFittedText(getButtonText(), area, juce::Justification::centred, 2);
        }
        if (isPreset)
            g.fillEllipse(getLocalBounds()
                              .toFloat()
                              .reduced(choiceMargin + 1.0f)
                              .removeFromTop(presetDotSize)
                              .removeFromRight(presetDotSize));
    }

protected:
    void mouseDown(const juce::MouseEvent& event) override
    {
        pressedSound = owner.instrument.oscillatorHere();
        juce::Button::mouseDown(event);
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        juce::Button::mouseUp(event);
        pressedSound.reset();
    }

private:
    ChoiceButtons& owner;
    int choice;
    bool isPreset = false;
    std::optional<OpenInstrument::OscillatorAt> pressedSound; // Empty for a screen reader, which presses at once.
};

class ChoiceButtons::NewButton final : public juce::Button {
public:
    NewButton(ChoiceButtons& ownerToUse, const juce::String& name) : Button(name), owner(ownerToUse)
    {
        setMouseClickGrabsKeyboardFocus(false);
    }

    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        getLookAndFeel().drawButtonBackground(g, *this, look::colour::control, isHovered, isPressed);
        g.setColour(look::colour::text.withMultipliedAlpha(isEnabled() ? 1.0f : 0.6f));
        auto area = getLocalBounds().reduced(choiceMargin);
        g.setFont(look::font::label());
        g.drawFittedText(getButtonText(), area.removeFromBottom(juce::roundToInt(look::font::label().getHeight())),
                         juce::Justification::centred, 1);
        const auto middle = area.toFloat().getCentre();
        g.fillRect(juce::Rectangle{sizeOfPlus, thicknessOfPlus}.withCentre(middle));
        g.fillRect(juce::Rectangle{thicknessOfPlus, sizeOfPlus}.withCentre(middle));
    }

private:
    void focusGained(FocusChangeType cause) override
    {
        juce::Button::focusGained(cause);
        owner.onGoToNew(getBounds());
    }

    ChoiceButtons& owner;
};

ChoiceButtons::ChoiceButtons(OpenInstrument& openInstrument, const ControlInfo& control, DrawPicture picture)
    : instrument(openInstrument), info(control), turn(openInstrument, control), drawPicture(std::move(picture))
{
    setTitle(toText(info.group));
    setDescription(toText(info.explanation));
    setWantsKeyboardFocus(true);
    for (int choice = 0; choice < static_cast<int>(info.choices.size()); ++choice)
        addChildComponent(buttons.add(std::make_unique<ChoiceButton>(*this, choice)));
    refresh();
}

void ChoiceButtons::addButtonForNew(const juce::String& name, const juce::String& tooltip, std::function<void()> onClick)
{
    forNew = std::make_unique<NewButton>(*this, name);
    forNew->setTooltip(tooltip);
    forNew->onClick = std::move(onClick);
    addAndMakeVisible(*forNew);
    resized();
}

void ChoiceButtons::setButtonsInRow(int count)
{
    inRow = count;
    resized();
}

void ChoiceButtons::refresh()
{
    setEnabled(instrument.canChange(info));
    const auto fromPreset = juce::roundToInt(instrument.presetValue(info));
    shownChoices = instrument.choicesNow(info);
    for (int choice = 0; choice < buttons.size(); ++choice) {
        buttons[choice]->setVisible(choice < shownChoices);
        buttons[choice]->showName(instrument.nameOfChoice(info, choice));
        buttons[choice]->setToggleState(choice == chosen(), juce::dontSendNotification);
        buttons[choice]->showAsPreset(choice == fromPreset);
    }
    const bool isInNoteNow = instrument.isInNote(info);
    if (std::exchange(isInNote, isInNoteNow) || isInNoteNow || hasKeyboardFocus(true))
        repaint(); // The ring around the chosen one.
}

void ChoiceButtons::redrawPictures()
{
    for (auto* button : buttons)
        button->repaint();
}

juce::Rectangle<int> ChoiceButtons::boundsOfChosen() const
{
    const auto* button = buttons[chosen()];
    return button != nullptr ? button->getBounds() : juce::Rectangle<int>{};
}

void ChoiceButtons::resized()
{
    const auto rows = (buttonCount() + inRow - 1) / inRow;
    const auto width = (getWidth() + choiceGap) / inRow;
    const auto height = (getHeight() + choiceGap) / rows;
    const auto boundsOf = [&](int place) {
        return juce::Rectangle{place % inRow * width, place / inRow * height, width - choiceGap, height - choiceGap};
    };
    for (int choice = 0; choice < buttons.size(); ++choice)
        buttons[choice]->setBounds(boundsOf(choice));
    if (forNew != nullptr)
        forNew->setBounds(boundsOf(shownChoices));
}

void ChoiceButtons::paintOverChildren(juce::Graphics& g)
{
    if (!juce::isPositiveAndBelow(chosen(), buttons.size()))
        return;
    if (isInNote)
        look::drawInNote(g, buttons[chosen()]->getBounds());
    if (!hasKeyboardFocus(true))
        return;
    g.setColour(look::colour::focus);
    g.drawRoundedRectangle(buttons[chosen()]->getBounds().toFloat().reduced(look::size::focusRing / 2),
                           look::size::corner, look::size::focusRing);
}

bool ChoiceButtons::keyPressed(const juce::KeyPress& key)
{
    const auto before = chosen();
    if (!turn.pressKey(key, inRow))
        return false;
    refresh();
    if (chosen() != before)
        onChoose();
    return true;
}

std::unique_ptr<juce::AccessibilityHandler> ChoiceButtons::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
}

} // namespace iconsequence
