#include "PlacesOfChain.h"
#include "EffectNames.h"

#include <cmath>

namespace iconsequence::mixer {

PlacesOfChain::PlaceButton::PlaceButton(int placeToShow, GlassSign& glassToUse)
    : Button(nameOfPlace(placeToShow)), place(placeToShow), glass(glassToUse)
{
    setMouseClickGrabsKeyboardFocus(false);
    describe(NoEffect{});
}

void PlacesOfChain::PlaceButton::mouseUp(const juce::MouseEvent& event)
{
    const auto previous = std::exchange(firstClick, std::nullopt);
    if (!isEmpty() && isDown() && event.mouseWasClicked() && event.mods.isLeftButtonDown() &&
        !event.mods.isPopupMenu()) {
        const auto click = PressTime::of(event);
        if (previous && click.isSecondAfter(*previous) && event.getNumberOfClicks() > 1)
            togglePower();
        else
            firstClick = click;
    }
    Button::mouseUp(event);
}

bool PlacesOfChain::PlaceButton::show(const Effect& effect)
{
    const auto* kindNow = kindOf(effect);
    const bool isOnNow = isSwitchedOn(effect);
    const auto now = PlacesOfChain::millisecondsNow();
    const bool kindChanged = std::exchange(kind, kindNow) != kindNow;
    if (kindChanged)
        firstClick.reset();
    const bool onChanged = isOn != isOnNow;
    const bool wasLit = lit;
    isOn = isOnNow;
    if (kind == nullptr) {
        stopTimer();
        lit = false;
    } else if (isOn) {
        if (onChanged || !lit) {
            lit = true;
            lastLitAt = now;
        }
        stopTimer();
    } else if (lit && now - lastLitAt >= litForMilliseconds) {
        lit = false;
        stopTimer();
    } else if (lit) {
        const auto left = lastLitAt + litForMilliseconds - now;
        startTimer(std::max(1, static_cast<int>(std::ceil(left))));
    } else {
        stopTimer();
    }
    if (!(kindChanged || onChanged || wasLit != lit))
        return false;
    if (kindChanged || onChanged)
        describe(effect);
    repaint();
    return true;
}

void PlacesOfChain::PlaceButton::timerCallback()
{
    const auto now = PlacesOfChain::millisecondsNow();
    if (!lit || isOn) {
        stopTimer();
        return;
    }
    const auto left = lastLitAt + litForMilliseconds - now;
    if (left > 0) {
        startTimer(std::max(1, static_cast<int>(std::ceil(left))));
        return;
    }
    lit = false;
    stopTimer();
    repaint();
    lightChanged();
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
    const bool isBelow = role == Role::below;
    if (isSign()) {
        paintSign(g, isHovered, isPressed);
        g.setColour(GlassSign::ofWords(isLit()));
    } else {
        look::drawButtonBody(g, *this, getLocalBounds(), isBelow ? look::colour::boxFill : look::colour::panel,
                             isBelow || role == Role::canTake ? look::colour::active : look::colour::divider,
                             isHovered, isPressed);
        g.setColour(isBelow ? look::colour::text : look::colour::textQuiet);
    }
    auto area = getLocalBounds().reduced(3);
    if (rackOf(place) == Rack::tracks) {
        constexpr int widthOfNumber = 13;
        g.setFont(look::font::label().boldened());
        g.drawText(juce::String(numberOf(place)), area.removeFromLeft(widthOfNumber), juce::Justification::centred,
                   false);
    }
    if (isSign()) {
        g.setFont(look::font::label().boldened());
        g.drawText(kind->shortName != nullptr ? kind->shortName : kind->name, area, juce::Justification::centred,
                   false);
    } else if (isBelow) {
        g.setFont(look::font::label());
        g.drawFittedText(nameOfDragged, area, juce::Justification::centred, 1);
    } else {
        g.setFont(look::font::label());
        g.drawText("+", area, juce::Justification::centred, false);
    }
}

void PlacesOfChain::PlaceButton::paintSign(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto bounds = getLocalBounds();
    glass.paint(g, bounds, isLit());
    if (isHovered || isPressed) {
        g.setColour(juce::Colours::white.withAlpha(isPressed ? 0.25f : 0.12f));
        g.fillRoundedRectangle(bounds.toFloat(), look::size::corner);
    }
    const auto drawEdge = [&](juce::Colour colour, float width) {
        g.setColour(colour);
        g.drawRoundedRectangle(bounds.toFloat().reduced(width / 2), look::size::corner, width);
    };
    if (hasKeyboardFocus(false))
        drawEdge(juce::Colours::white, look::size::focusRing);
    else if (role == DraggedEffect::Role::canTake)
        drawEdge(look::Skin{}.ribbitGreen, look::size::focusRing);
}

bool PlacesOfChain::PlaceButton::showDrag(const DraggedEffect* dragged)
{
    nameOfDragged = dragged != nullptr ? dragged->name : juce::String{};
    const auto roleNow = dragged != nullptr ? dragged->roleOf(place) : DraggedEffect::Role::none;
    if (std::exchange(role, roleNow) == roleNow)
        return false;
    setAlpha(role == DraggedEffect::Role::old ? alphaOfOldPlace : 1.0f);
    repaint();
    return true;
}

PlacesOfChain::PlacesOfChain(Rack rack)
{
    setInterceptsMouseClicks(false, true);
    for (int place = firstPlaceOf(rack); place < firstPlaceOf(rack) + placesIn(rack); ++place) {
        auto* button = buttons.add(new PlaceButton(place, glass));
        button->onClick = [this, button, place] { press(*button, place); };
        button->togglePower = [this, place] { onTogglePower(place); };
        button->lightChanged = [this] { onNewLight(); };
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

void PlacesOfChain::showOnly(std::optional<int> place)
{
    onlyPlace = place;
    for (auto* button : buttons)
        button->setVisible(!onlyPlace || button->place == *onlyPlace);
    resized();
}

void PlacesOfChain::show(std::span<const Effect> effects)
{
    bool isNew = false;
    for (int number = 0; number < buttons.size(); ++number)
        isNew |= buttons[number]->show(effects[static_cast<size_t>(number)]);
    if (isNew)
        onNewLight();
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
        if (button->isVisible() && button->getBounds().contains(point))
            return button->place;
    return {};
}

void PlacesOfChain::showDrag(const DraggedEffect* dragged)
{
    bool isNew = false;
    for (auto* button : buttons)
        isNew |= button->showDrag(dragged);
    if (isNew)
        onNewLight();
}

void PlacesOfChain::paintLight(juce::Graphics& g)
{
    for (auto* button : buttons)
        if (button->isVisible() && button->isLit())
            glass.paintLightAround(g, button->getBounds(), button->getAlpha());
}

void PlacesOfChain::resized()
{
    constexpr int spaceUnderPlace = 3;
    const int step = getHeight() / buttons.size();
    for (int number = 0; number < buttons.size(); ++number) {
        const int row = buttons[number]->place == onlyPlace ? buttons.size() - 1 : number;
        buttons[number]->setBounds(0, row * step, getWidth(), step - spaceUnderPlace);
    }
}

} // namespace iconsequence::mixer
