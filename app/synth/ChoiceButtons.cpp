#include "ChoiceButtons.h"
#include "ControlLayout.h"
#include "ToText.h"

#include <algorithm>

namespace iconsequence {

namespace {
constexpr int choiceGap = synthpage::gapInBlock;
constexpr int choiceMargin = 3;
constexpr float presetDotSize = 6.0f;
constexpr int anyRadioGroup = 1; // Only tells screen readers that one of the buttons is on at a time.
} // namespace

class ChoiceButtons::ChoiceButton final : public WithRightClick<juce::Button> {
public:
    ChoiceButton(ChoiceButtons& ownerToUse, int choiceToShow)
        : WithRightClick(juce::String{}), owner(ownerToUse), choice(choiceToShow)
    {
        // The buttons show it with the news of the change. Right here, this one could be deleted.
        rightClick.action = [this] { return owner.instrument.takeOutOfNote(owner.info); };
        setWantsKeyboardFocus(false); // The arrow keys walk through all of them, as one control.
        setRadioGroupId(anyRadioGroup, juce::dontSendNotification);
        onClick = [this] {
            const auto pressed = std::exchange(pressedOn, std::nullopt);
            const auto* list = findParentComponentOfClass<juce::Viewport>();
            if (list != nullptr && list->isCurrentlyScrollingOnDrag())
                return;
            if (pressed && !owner.instrument.isStillOn(pressed)) {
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
        const auto wasInNote = std::exchange(isInNote, owner.isInNote);
        if (name == getButtonText() && wasInNote == isInNote)
            return;
        setButtonText(name);
        setTitle(toText(owner.info.group) + " " + name);
        setTooltip(name + ". " + owner.getDescription() + (isInNote ? howToTakeOutOfNote : ""));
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
        pressedOn = owner.instrument.controlHere(owner.info);
        WithRightClick::mouseDown(event);
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        WithRightClick::mouseUp(event);
        pressedOn.reset();
    }

private:
    ChoiceButtons& owner;
    int choice;
    bool isPreset = false, isInNote = false;
    std::optional<OpenInstrument::ControlAt> pressedOn; // Empty for a screen reader, which presses at once.
};

ChoiceButtons::ChoiceButtons(OpenInstrument& openInstrument, const ControlInfo& control, DrawPicture picture)
    : instrument(openInstrument), info(control), turn(openInstrument, control), drawPicture(std::move(picture))
{
    setTitle(toText(info.group));
    setDescription(toText(info.explanation));
    setWantsKeyboardFocus(true);
    refresh();
}

void ChoiceButtons::addButton(juce::Button& button)
{
    others.push_back(&button);
    addChildComponent(button);
    resized();
}

int ChoiceButtons::buttonCount() const
{
    return buttons.size() + static_cast<int>(std::ranges::count_if(others, &juce::Button::isVisible));
}

void ChoiceButtons::setButtonsInRow(int count)
{
    inRow = count;
    resized();
}

void ChoiceButtons::refresh()
{
    setEnabled(instrument.canChange(info));
    const auto wasInNote = std::exchange(isInNote, instrument.isInNote(info));
    const auto fromPreset = instrument.placeInPreset(info);
    shownAsChosen = chosen();
    buttons.removeLast(std::max(buttons.size() - instrument.choicesNow(info), 0));
    while (buttons.size() < instrument.choicesNow(info))
        addAndMakeVisible(buttons.add(std::make_unique<ChoiceButton>(*this, buttons.size())));
    for (int choice = 0; choice < buttons.size(); ++choice) {
        buttons[choice]->showName(instrument.nameOfChoice(info, choice));
        buttons[choice]->setToggleState(choice == shownAsChosen, juce::dontSendNotification);
        buttons[choice]->showAsPreset(choice == fromPreset);
    }
    resized(); // One button can go as another one comes, and then the size stays the same.
    if (wasInNote || isInNote || hasKeyboardFocus(true))
        repaint(); // The ring around the chosen one.
}

void ChoiceButtons::followHeard()
{
    if (shownAsChosen != chosen() || isEnabled() != instrument.canChange(info))
        refresh();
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
    int place = buttons.size();
    for (auto* button : others)
        if (button->isVisible())
            button->setBounds(boundsOf(place++));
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
    const auto inset = static_cast<float>(isInNote ? synthpage::focusInsetInNote : 0);
    const auto ring = buttons[chosen()]->getBounds().toFloat().reduced(look::size::focusRing / 2 + inset);
    g.drawRoundedRectangle(ring, look::size::corner - inset, look::size::focusRing);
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
