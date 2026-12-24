#include "LargePanel.h"

namespace iconsequence {

namespace {
constexpr int closeButtonWidth = 96;
}

LargePanel::LargePanel(const juce::String& title, std::unique_ptr<juce::Component> panelContent)
    : content(std::move(panelContent))
{
    setTitle(title);
    setWantsKeyboardFocus(true);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
    addAndMakeVisible(closeButton);
    addAndMakeVisible(*content);

    // Closing deletes the button, so it has to wait until the button has finished with this click.
    closeButton.onClick = [this] { triggerAsyncUpdate(); };
}

void LargePanel::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::page);
    look::drawPanel(g, getLocalBounds());
    g.setColour(look::colour::outline);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(look::size::outline / 2), look::size::corner,
                           look::size::outline);

    const auto titleRow = getLocalBounds().reduced(look::size::gap).removeFromTop(look::size::touchTarget);
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    g.drawText(getTitle(), titleRow.withTrimmedLeft(look::size::gap), juce::Justification::centredLeft);
}

void LargePanel::resized()
{
    auto area = getLocalBounds().reduced(look::size::gap);
    closeButton.setBounds(area.removeFromTop(look::size::touchTarget).removeFromRight(closeButtonWidth));
    area.removeFromTop(look::size::gap);
    content->setBounds(area);
}

bool LargePanel::keyPressed(const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey)
        return false;

    triggerAsyncUpdate();
    return true;
}

void LargePanel::handleAsyncUpdate()
{
    const auto close = onClose; // A copy, because the original may be deleted while it runs.
    close();
}

} // namespace iconsequence
