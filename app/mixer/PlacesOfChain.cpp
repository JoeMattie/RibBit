#include "PlacesOfChain.h"
#include "EffectNames.h"

namespace iconsequence::mixer {

PlacesOfChain::PlaceButton::PlaceButton(int placeToShow) : Button(nameOfPlace(placeToShow)), place(placeToShow)
{
    setMouseClickGrabsKeyboardFocus(false);
    describe(NoEffect{});
}

void PlacesOfChain::PlaceButton::show(const Effect& effect)
{
    const auto* kindNow = kindOf(effect);
    const bool isOnNow = isSwitchedOn(effect);
    if (std::exchange(kind, kindNow) == kindNow && isOn == isOnNow)
        return;
    isOn = isOnNow;
    describe(effect);
    repaint();
}

void PlacesOfChain::PlaceButton::describe(const Effect& effect)
{
    setTooltip(tooltipOfLink(place, effect));
    if (isEmpty())
        setTitle("Add an effect to " + getName());
    else
        setTitle("Show " + getName() + " " + bothNamesOf(*kind) + (isOn ? "" : ", off"));
}

void PlacesOfChain::PlaceButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    using Role = DraggedEffect::Role;
    const bool canTake = role == Role::canTake || role == Role::below;
    const auto fill = role == Role::below ? look::colour::boxFill
                      : isEmpty()         ? look::colour::panel
                                          : look::colour::control;
    const auto edge = canTake ? look::colour::active : isEmpty() ? look::colour::divider : look::colour::outline;
    look::drawButtonBody(g, *this, getLocalBounds(), fill, edge, isHovered, isPressed);
    if (role == Role::below) {
        g.setColour(look::colour::text);
        g.setFont(look::font::label());
        g.drawFittedText(nameOfDragged, getLocalBounds().reduced(3), juce::Justification::centred, 1);
        return;
    }
    g.setColour(isOn ? look::colour::text : look::colour::textQuiet);
    const bool hasOneLine = rackOf(place) == Rack::master; // Each of its places is only as high as a send.
    if (isEmpty()) {
        g.setFont(hasOneLine ? look::font::label() : look::font::readout());
        g.drawText("+", getLocalBounds(), juce::Justification::centred, false);
        return;
    }
    g.setFont(look::font::label());
    const juce::String name = kind->shortName != nullptr ? kind->shortName : kind->name;
    if (hasOneLine)
        g.drawText(name, getLocalBounds().reduced(3), juce::Justification::centred, false);
    else
        g.drawFittedText(isOn ? name : name + "\noff", getLocalBounds().reduced(3), juce::Justification::centred, 2);
}

void PlacesOfChain::PlaceButton::showDrag(const DraggedEffect* dragged)
{
    nameOfDragged = dragged != nullptr ? dragged->name : juce::String{};
    const auto roleNow = dragged != nullptr ? dragged->roleOf(place) : DraggedEffect::Role::none;
    if (std::exchange(role, roleNow) == roleNow)
        return;
    setAlpha(role == DraggedEffect::Role::old ? alphaOfOldPlace : 1.0f);
    repaint();
}

PlacesOfChain::PlacesOfChain(Rack rack)
{
    setInterceptsMouseClicks(false, true);
    for (int place = firstPlaceOf(rack); place < firstPlaceOf(rack) + placesIn(rack); ++place) {
        auto* button = buttons.add(new PlaceButton(place));
        button->onClick = [this, button, place] { press(*button, place); };
        addAndMakeVisible(button);
    }
}

void PlacesOfChain::press(PlaceButton& button, int place)
{
    onShowEffect(place);
    if (!button.isEmpty())
        return;
    const auto isStillEmpty = [this, &button] {
        beforePutIn();
        return button.isEmpty();
    };
    list.open(button, place, isStillEmpty, [this, place](const EffectKind& kind) { onPutIn(place, kind.usual); });
}

void PlacesOfChain::closeList()
{
    list.close();
}

void PlacesOfChain::show(std::span<const Effect> effects)
{
    for (int number = 0; number < buttons.size(); ++number)
        buttons[number]->show(effects[static_cast<size_t>(number)]);
}

bool PlacesOfChain::hasFocusAt(int place) const
{
    return buttons[numberOf(place) - 1]->hasKeyboardFocus(false);
}

std::optional<int> PlacesOfChain::placeAt(juce::Point<int> point) const
{
    if (!isVisible())
        return {};
    for (const auto* button : buttons)
        if (button->getBounds().contains(point))
            return button->place;
    return {};
}

void PlacesOfChain::showDrag(const DraggedEffect* dragged)
{
    for (auto* button : buttons)
        button->showDrag(dragged);
}

void PlacesOfChain::resized()
{
    constexpr int spaceUnderPlace = 3;
    const int step = getHeight() / buttons.size();
    for (int number = 0; number < buttons.size(); ++number)
        buttons[number]->setBounds(0, number * step, getWidth(), step - spaceUnderPlace);
}

} // namespace iconsequence::mixer
