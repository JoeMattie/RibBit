#include "PlacesOfChain.h"

namespace iconsequence::mixer {

PlacesOfChain::PlaceButton::PlaceButton(int placeToShow) : Button(nameOfPlace(placeToShow)), place(placeToShow)
{
    setMouseClickGrabsKeyboardFocus(false);
    describe();
}

void PlacesOfChain::PlaceButton::show(const Effect& effect)
{
    const auto* kindNow = kindOf(effect);
    const bool isOnNow = isSwitchedOn(effect);
    if (std::exchange(kind, kindNow) == kindNow && isOn == isOnNow)
        return;
    isOn = isOnNow;
    describe();
    repaint();
}

void PlacesOfChain::PlaceButton::describe()
{
    if (isEmpty()) {
        setTitle("Add an effect to " + getName());
        setTooltip("Adds an effect to " + getName() + ". " + howToHear(place, "it"));
        return;
    }
    const auto what = getName() + " " + kind->name;
    setTitle("Show " + what + (isOn ? "" : ", off"));
    setTooltip("Shows the settings of " + what + (isOn ? "." : ", which is off."));
}

void PlacesOfChain::PlaceButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto fill = isEmpty() ? look::colour::panel : look::colour::control;
    const auto edge = isEmpty() ? look::colour::divider : look::colour::outline;
    look::drawButtonBody(g, *this, getLocalBounds(), fill, edge, isHovered, isPressed);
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

void PlacesOfChain::resized()
{
    constexpr int spaceUnderPlace = 3;
    const int step = getHeight() / buttons.size();
    for (int number = 0; number < buttons.size(); ++number)
        buttons[number]->setBounds(0, number * step, getWidth(), step - spaceUnderPlace);
}

} // namespace iconsequence::mixer
