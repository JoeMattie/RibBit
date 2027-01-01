#include "ChoiceButton.h"

namespace iconsequence {

ChoiceButton::ChoiceButton(const juce::String& label, const juce::String& explanationToShow,
                           juce::StringArray choicesToOffer)
    : Button(label), explanation(explanationToShow), choices(std::move(choicesToOffer))
{
    setMouseClickGrabsKeyboardFocus(false);
    onClick = [this] { openList(); };
    show(0);
}

void ChoiceButton::show(int choice)
{
    shown = choice;
    setTitle(getButtonText() + ", " + choices[shown]);
    setTooltip(getTitle() + ". " + explanation);
    repaint();
}

void ChoiceButton::openList()
{
    juce::PopupMenu menu;
    for (int choice = 0; choice < choices.size(); ++choice)
        menu.addItem(choice + 1, choices[choice], true, choice == shown);
    const auto options =
        juce::PopupMenu::Options{}.withTargetComponent(this).withStandardItemHeight(look::size::touchTarget);
    menu.showMenuAsync(options, [button = SafePointer<ChoiceButton>{this}](int item) {
        if (button != nullptr && item > 0)
            button->onChoose(item - 1);
    });
}

void ChoiceButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    getLookAndFeel().drawButtonBackground(g, *this, look::colour::control, isHovered, isPressed);

    auto area = getLocalBounds().reduced(9, 5);
    constexpr int labelHeight = 14;
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    g.drawText(getButtonText(), area.removeFromTop(labelHeight), juce::Justification::centredLeft, false);

    g.setColour(look::colour::text);
    constexpr int arrowWidth = 11;
    constexpr float arrowHeight = 7.0f;
    const auto arrow =
        area.removeFromRight(arrowWidth).toFloat().withSizeKeepingCentre(arrowWidth, arrowHeight)
            .translated(0, -1.0f);
    area.removeFromRight(4);
    juce::Path triangle;
    triangle.addTriangle(arrow.getTopLeft(), arrow.getTopRight(), {arrow.getCentreX(), arrow.getBottom()});
    g.fillPath(triangle);

    g.setFont(look::font::heading());
    g.reduceClipRegion(area);
    g.drawFittedText(choices[shown], area, juce::Justification::centredLeft, 1);
}

} // namespace iconsequence
