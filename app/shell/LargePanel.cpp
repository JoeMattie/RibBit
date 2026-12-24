#include "LargePanel.h"

namespace iconsequence {

namespace {
constexpr int closeButtonWidth = 96;

int widthOfTitle(const juce::String& title)
{
    return juce::GlyphArrangement::getStringWidthInt(look::font::heading(), title);
}
} // namespace

LargePanel::LargePanel(const juce::String& title, std::unique_ptr<juce::Component> panelContent)
    : content(std::move(panelContent))
{
    setTitle(title);
    setWantsKeyboardFocus(true);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
    addAndMakeVisible(closeButton);
    addAndMakeVisible(*content);
    if (auto* withTitleRow = dynamic_cast<PanelTitleRow*>(content.get())) {
        contentTitleRow = &withTitleRow->titleRow();
        addAndMakeVisible(*contentTitleRow);
    }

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
    auto titleRow = area.removeFromTop(look::size::touchTarget);
    closeButton.setBounds(titleRow.removeFromRight(closeButtonWidth));
    if (contentTitleRow != nullptr)
        contentTitleRow->setBounds(
            titleRow.withTrimmedLeft(widthOfTitle(getTitle()) + 3 * look::size::gap).withTrimmedRight(look::size::gap));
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
