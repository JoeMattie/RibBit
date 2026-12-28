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
    const auto place = content->getLocalBounds()
                           .withCentre(from.getCentre())
                           .withY(from.getBottom() + look::size::gap)
                           .constrainedWithin(getLocalBounds().reduced(look::size::gap));
    jassert(!place.intersects(from)); // No room under the button.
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
