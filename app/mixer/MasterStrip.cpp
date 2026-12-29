#include "MasterStrip.h"
#include "TrackStrip.h"

namespace iconsequence::mixer {

namespace {
// Each is as high as two sends of the tracks beside it.
constexpr int placeStep = effectPlaceCount / chainPlaceCount * TrackStrip::sendStep;
constexpr int spaceUnderPlace = 3;
} // namespace

MasterStrip::PlaceButton::PlaceButton(int place) : Button(nameOfPlace(place))
{
    setMouseClickGrabsKeyboardFocus(false);
    describe();
}

void MasterStrip::PlaceButton::show(const Effect& effect)
{
    const auto* kindNow = kindOf(effect);
    const bool isOnNow = isSwitchedOn(effect);
    if (std::exchange(kind, kindNow) == kindNow && isOn == isOnNow)
        return;
    isOn = isOnNow;
    describe();
    repaint();
}

void MasterStrip::PlaceButton::describe()
{
    if (isEmpty()) {
        setTitle("Add an effect to " + getName());
        setTooltip("Adds an effect to " + getName() + ". The whole song goes through it.");
        return;
    }
    const auto what = getName() + " " + kind->name;
    setTitle("Show " + what + (isOn ? "" : ", off"));
    setTooltip("Slides to the settings of " + what + (isOn ? "." : ", which is off."));
}

void MasterStrip::PlaceButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto fill = isEmpty() ? look::colour::panel : look::colour::control;
    const auto edge = isEmpty() ? look::colour::divider : look::colour::outline;
    look::drawButtonBody(g, *this, getLocalBounds(), fill, edge, isHovered, isPressed);
    g.setColour(isOn ? look::colour::text : look::colour::textQuiet);
    if (isEmpty()) {
        g.setFont(look::font::readout());
        g.drawText("+", getLocalBounds(), juce::Justification::centred, false);
        return;
    }
    g.setFont(look::font::label());
    const juce::String name = kind->shortName != nullptr ? kind->shortName : kind->name;
    g.drawFittedText(isOn ? name : name + "\noff", getLocalBounds().reduced(3), juce::Justification::centred, 2);
}

MasterStrip::MasterStrip() : VolumeControl("Master", "Master volume", Song{}.masterVolume)
{
    for (int place = effectPlaceCount; place < allEffectPlaceCount; ++place) {
        auto* button = places.add(new PlaceButton(place));
        button->onClick = [this, button, place] { press(*button, place); };
        addAndMakeVisible(button);
    }
}

void MasterStrip::press(PlaceButton& button, int place)
{
    if (!button.isEmpty())
        return onShowEffect(place);
    const auto isStillEmpty = [this, &button] {
        beforePutIn();
        return button.isEmpty();
    };
    list.open(button, place, isStillEmpty, [this, place](const EffectKind& kind) { onPutIn(place, kind.usual); });
}

void MasterStrip::forgetInput()
{
    VolumeControl::forgetInput();
    list.close();
}

void MasterStrip::showEffects(const ChainPlaces& effects)
{
    for (int number = 0; number < places.size(); ++number)
        places[number]->show(effects[static_cast<size_t>(number)]);
}

void MasterStrip::showPlaces(bool areShown)
{
    for (auto* button : places)
        button->setVisible(areShown);
    placeLabel(areShown ? 0 : TrackStrip::spaceForSends);
}

void MasterStrip::focusPlace(int place)
{
    places[numberOf(place) - 1]->grabKeyboardFocus();
}

bool MasterStrip::hasFocusAt(int place) const
{
    return places[numberOf(place) - 1]->hasKeyboardFocus(false);
}

void MasterStrip::resized()
{
    for (int number = 0; number < places.size(); ++number)
        places[number]->setBounds(besideStrip, TrackStrip::aboveSends + number * placeStep,
                                  getWidth() - 2 * besideStrip, placeStep - spaceUnderPlace);
    placeFader(TrackStrip::spaceForSends);
}

} // namespace iconsequence::mixer
