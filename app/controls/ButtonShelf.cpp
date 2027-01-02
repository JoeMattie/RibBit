#include "ButtonShelf.h"

namespace iconsequence {

ButtonShelf::ButtonShelf()
{
    viewport.setViewedComponent(&content, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::nonHover);
    addAndMakeVisible(viewport);
}

void ButtonShelf::setWords(const juce::String& newHeading, const juce::String& newWordsWhenEmpty)
{
    heading = newHeading;
    setTitle(heading);
    wordsWhenEmpty = newWordsWhenEmpty;
    repaint();
}

void ButtonShelf::fill(Buttons newButtons)
{
    buttons = std::move(newButtons);
    for (const auto& button : buttons)
        content.addAndMakeVisible(*button);
    placeButtons();
}

const juce::TextButton* ButtonShelf::buttonAt(juce::Point<int> placeInView) const
{
    const auto place = content.getLocalPoint(&viewport, placeInView);
    const auto found =
        std::ranges::find_if(buttons, [&](const auto& button) { return button->getBounds().contains(place); });
    return found == buttons.end() ? nullptr : found->get();
}

std::optional<juce::Rectangle<int>> ButtonShelf::areaAt(juce::Point<int> placeInView) const
{
    const auto* button = buttonAt(placeInView);
    if (button == nullptr)
        return std::nullopt;
    return viewport.getLocalArea(&content, button->getBounds());
}

void ButtonShelf::showChosen()
{
    for (const auto& button : buttons) {
        if (!button->getToggleState())
            continue;
        const auto view = viewport.getViewArea();
        if (button->getY() < view.getY())
            viewport.setViewPosition(0, button->getY());
        else if (button->getBottom() > view.getBottom())
            viewport.setViewPosition(0, button->getBottom() - view.getHeight());
    }
}

void ButtonShelf::resized()
{
    viewport.setBounds(getLocalBounds().withTrimmedTop(headingHeight));
    placeButtons();
    showChosen();
}

void ButtonShelf::paint(juce::Graphics& g)
{
    auto area = getLocalBounds();
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    g.drawText(heading, area.removeFromTop(headingHeight), juce::Justification::centredLeft);
    if (buttons.empty())
        g.drawText(wordsWhenEmpty, area, juce::Justification::centred);
}

// The room for the scroll bar stays free, so that no button moves when it comes.
void ButtonShelf::placeButtons()
{
    constexpr int leastButtonWidth = 105;
    const auto width = viewport.getWidth() - viewport.getScrollBarThickness();
    const auto columns = juce::jmax(1, width / leastButtonWidth);
    const auto columnWidth = width / columns;
    const auto rowHeight = viewport.getHeight() / rowsInView;
    for (int index = 0; index < static_cast<int>(buttons.size()); ++index)
        buttons[static_cast<size_t>(index)]->setBounds(index % columns * columnWidth, index / columns * rowHeight,
                                                       columnWidth - gapBetweenButtons, rowHeight - gapBetweenButtons);
    content.setSize(width, buttons.empty() ? 0 : buttons.back()->getBottom());
}

} // namespace iconsequence
