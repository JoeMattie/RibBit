#include "LargePanel.h"

namespace iconsequence {

namespace {
constexpr int closeButtonWidth = 72;
constexpr int spaceAroundContent = 6;
constexpr int spaceAroundPartOverGrid = 4; // Above and below it
constexpr int spaceUnderTitle = 2;

juce::Rectangle<int> buttonsIn(juce::Rectangle<int> part)
{
    return part.reduced(look::size::gap, 0).withTrimmedTop(spaceAroundContent).withHeight(look::size::touchTarget);
}

// The two parts as one shape. The title may be narrower, and then the right side has a step.
juce::Path outlineOf(juce::Rectangle<float> title, juce::Rectangle<float> content)
{
    juce::Path shape;
    if (title.isEmpty() || title.getWidth() >= content.getWidth()) {
        shape.addRoundedRectangle(title.getUnion(content), look::size::corner);
        return shape;
    }
    shape.startNewSubPath(title.getTopLeft());
    for (const auto corner : {title.getTopRight(), content.getTopLeft().withX(title.getRight()), content.getTopRight(),
                              content.getBottomRight(), content.getBottomLeft()})
        shape.lineTo(corner);
    shape.closeSubPath();
    return shape.createPathWithRoundedCorners(look::size::corner);
}
} // namespace

LargePanel::LargePanel(const juce::String& title, std::unique_ptr<juce::Component> panelContent, bool showClose)
    : content(std::move(panelContent)), hasTitle(dynamic_cast<PanelWithoutTitle*>(content.get()) == nullptr)
{
    setTitle(title);
    setWantsKeyboardFocus(true);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
    if (hasTitle && showClose)
        addAndMakeVisible(closeButton);
    addAndMakeVisible(*content);
    if (auto* withTitleRow = dynamic_cast<PanelTitleRow*>(content.get())) {
        contentTitleRow = &withTitleRow->titleRow();
        addAndMakeVisible(*contentTitleRow);
    }
    if (auto* withPartOverGrid = dynamic_cast<PanelOverGrid*>(content.get())) {
        overGrid = &withPartOverGrid->partOverGrid();
        addAndMakeVisible(*overGrid);
    }
    if (auto* withRow = dynamic_cast<PanelOverLowerRow*>(content.get())) {
        overControls = &withRow->rowOverControls();
        addAndMakeVisible(*overControls);
    }

    // Closing deletes the button, so it has to wait until the button has finished with this click.
    closeButton.onClick = [this] { triggerAsyncUpdate(); };
}

void LargePanel::place(juce::Rectangle<int> titlePart, juce::Rectangle<int> contentPart, juce::Rectangle<int> gridPart,
                       juce::Rectangle<int> rowPart)
{
    auto whole = hasTitle ? titlePart.getUnion(contentPart) : contentPart;
    if (showsBoard())
        whole = whole.getUnion(gridPart);
    if (overControls != nullptr)
        whole = whole.getUnion(rowPart);
    rowBounds = overControls != nullptr ? rowPart - whole.getPosition() : juce::Rectangle<int>{};
    gridBounds = showsBoard() ? gridPart - whole.getPosition() : juce::Rectangle<int>{};
    titleBounds = hasTitle ? titlePart - whole.getPosition() : juce::Rectangle<int>{};
    contentBounds = contentPart.withTop(hasTitle ? titlePart.getBottom() : contentPart.getY()) - whole.getPosition();
    setBounds(whole);

    constexpr int gap = look::size::gap;
    auto inside = contentBounds.reduced(gap, spaceAroundContent);
    if (hasTitle) {
        auto row = buttonsIn(titleBounds);
        if (closeButton.isVisible()) {
            closeButton.setBounds(row.removeFromRight(closeButtonWidth));
            row.removeFromRight(gap);
        }
        if (contentTitleRow != nullptr)
            contentTitleRow->setBounds(row);
        inside.setTop(contentBounds.getY() + spaceUnderTitle);
    }
    content->setBounds(inside);
    if (showsBoard())
        overGrid->setBounds(gridBounds.reduced(gap, spaceAroundPartOverGrid));
    if (overControls != nullptr)
        overControls->setBounds(buttonsIn(rowBounds));
}

void LargePanel::showMixerParts(MixerLayout layoutToShow, bool shelf, juce::Rectangle<int> boardArea)
{
    overGrid->setVisible(!boardArea.isEmpty());
    content->setVisible(shelf);
    overControls->setVisible(shelf);
    const auto areas = layout::areaBounds();
    gridBounds = boardArea - getPosition();
    if (showsBoard()) {
        dynamic_cast<PanelOverGrid&>(*content).setLayout(layoutToShow);
        overGrid->setBounds(gridBounds.reduced(look::size::gap, spaceAroundPartOverGrid));
    }
    contentBounds = shelf ? areas.largePanel - getPosition() : juce::Rectangle<int>{};
    rowBounds = shelf ? areas.panelRow - getPosition() : juce::Rectangle<int>{};
    repaint();
}

bool LargePanel::covers(juce::Rectangle<int> placeOnPage) const
{
    const auto place = placeOnPage - getPosition();
    return titleBounds.intersects(place) || contentBounds.intersects(place) || gridBounds.intersects(place) ||
           rowBounds.intersects(place);
}

void LargePanel::paint(juce::Graphics& g)
{
    g.setColour(look::colour::page);
    g.fillRect(titleBounds);
    g.fillRect(contentBounds);
    g.fillRect(gridBounds);
    g.setColour(look::colour::panel);
    g.fillPath(outlineOf(titleBounds.toFloat(), contentBounds.toFloat()));
    g.fillPath(outlineOf({}, gridBounds.toFloat()));
    if (!rowBounds.isEmpty())
        look::drawPanel(g, rowBounds); // As if its buttons stood on the panels below it.
    g.setColour(look::colour::outline);
    constexpr float half = look::size::outline / 2;
    const auto title = titleBounds.toFloat().withTrimmedTop(half).withTrimmedRight(half).withTrimmedLeft(half);
    const auto body = contentBounds.toFloat().reduced(half);
    g.strokePath(outlineOf(hasTitle ? title : juce::Rectangle<float>{}, body),
                 juce::PathStrokeType{look::size::outline});
    if (showsBoard())
        g.strokePath(outlineOf({}, gridBounds.toFloat().reduced(half)), juce::PathStrokeType{look::size::outline});

    if (!hasTitle || contentTitleRow != nullptr)
        return;
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    g.drawText(getTitle(), closeButton.getBounds().withLeft(2 * look::size::gap).withRight(closeButton.getX()),
               juce::Justification::centredLeft);
}

bool LargePanel::hitTest(int x, int y)
{
    return titleBounds.contains(x, y) || contentBounds.contains(x, y) || gridBounds.contains(x, y) ||
           rowBounds.contains(x, y);
}

bool LargePanel::keyPressed(const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey)
        return false;

    auto* withStepBack = dynamic_cast<PanelWithStepBack*>(content.get());
    if (!onEscape() && (withStepBack == nullptr || !withStepBack->goBack()))
        triggerAsyncUpdate();
    return true;
}

void LargePanel::handleAsyncUpdate()
{
    const auto close = onClose; // A copy, because the original may be deleted while it runs.
    close();
}

} // namespace iconsequence
