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

    // The panel may delete itself here, so the call has to outlive this button's own click.
    closeButton.onClick = [this] { juce::MessageManager::callAsync(onClose); };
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

    juce::MessageManager::callAsync(onClose);
    return true;
}

} // namespace iconsequence
