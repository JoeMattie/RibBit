#include "Drawer.h"

namespace iconsequence {

Drawer::Drawer(juce::Button& buttonThatOpensIt, std::unique_ptr<juce::Component> drawerContent)
    : button(buttonThatOpensIt), content(std::move(drawerContent))
{
    setTitle(button.getTitle());
    setWantsKeyboardFocus(true);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
    addAndMakeVisible(*content);
    button.setToggleState(true, juce::dontSendNotification);
}

Drawer::~Drawer()
{
    button.setToggleState(false, juce::dontSendNotification);
}

void Drawer::paintOverChildren(juce::Graphics& g)
{
    g.setColour(look::colour::outline);
    g.drawRoundedRectangle(content->getBounds().toFloat().reduced(look::size::outline / 2), look::size::corner,
                           look::size::outline);
}

void Drawer::resized()
{
    const auto from = placeOfButton();
    auto page = getLocalBounds().reduced(look::size::gap);
    const auto areas = layout::areaBounds();
    if (areas.controls.contains(from)) {
        // Keep Options over the playing surface so the notes remain visible.
        page.setTop(areas.synth.getY());
        page.setRight(areas.footerViews.getX());
    }
    const auto under = content->getLocalBounds().withCentre(from.getCentre()).withY(from.getBottom() + look::size::gap);
    const auto hasRoom = under.getBottom() <= page.getBottom();
    const auto place = (hasRoom ? under : under.withBottomY(from.getY() - look::size::gap)).constrainedWithin(page);
    jassert(!place.intersects(from)); // No room above the button either.
    content->setBounds(place);
}

bool Drawer::hitTest(int x, int y)
{
    return isButtonCovered || !placeOfButton().contains(x, y);
}

bool Drawer::keyPressed(const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey)
        return false;

    const auto close = onEscape; // A copy, because the original may be deleted while it runs.
    close();
    return true;
}

void Drawer::mouseDown(const juce::MouseEvent&)
{
    const auto close = onClickOutside;
    close();
}

} // namespace iconsequence
