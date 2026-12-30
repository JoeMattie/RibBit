#include "FootSwitch.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

void drawLamp(juce::Graphics& g, const PedalDesign& design, bool isOn)
{
    if (const auto& picture = isOn ? design.lampOn : design.lampOff)
        picture->draw(g, design.lamp);
    g.setFont(design.fontOfButtons());
    drawOnPedal(g, design.lettersOfSwitch(), isOn ? "On" : "Off", design.onWord, design.onWordAt);
}

void FootSwitch::standOn(std::shared_ptr<const PedalDesign> pedal)
{
    design = std::move(pedal);
    const bool isInParts = design != nullptr && design->hasSwitchInParts;
    setInterceptsMouseClicks(!isInParts, false);
    hand = Hand::none;
    pace.stopTimer();
    lever = end;
    repaint();
}

void FootSwitch::show(bool isOn)
{
    setToggleState(isOn, juce::dontSendNotification);
    end = isOn ? 1.0f : 0.0f;
    beginToMove();
}

size_t FootSwitch::pictureOfLever() const
{
    return static_cast<size_t>(std::lround(lever * static_cast<float>(design->lever->pictures.size() - 1)));
}

void FootSwitch::setLever(float place)
{
    const auto before = pictureOfLever();
    lever = place;
    if (pictureOfLever() != before)
        repaint();
}

void FootSwitch::beginToMove()
{
    constexpr int millisecondsPerPicture = 20;
    if (!hasLever() || hand == Hand::follows || pace.isTimerRunning() || juce::exactlyEqual(lever, end))
        return;
    if (showsLessMovement())
        return setLever(end);
    moveOn();
    pace.startTimer(millisecondsPerPicture);
}

void FootSwitch::moveOn()
{
    const float step = 1 / static_cast<float>(design->lever->pictures.size() - 1);
    setLever(lever + std::clamp(end - lever, -step, step));
    if (juce::exactlyEqual(lever, end))
        pace.stopTimer();
}

void FootSwitch::mouseDown(const juce::MouseEvent& event)
{
    hand = Hand::none;
    leverAtPress = end;
    RackButton::mouseDown(event);
}

void FootSwitch::mouseDrag(const juce::MouseEvent& event)
{
    if (!hasLever() || rightClick.hasUsedPress())
        return RackButton::mouseDrag(event);
    if (hand == Hand::isDone)
        return;
    constexpr float slipOfClick = 4;
    const float up = event.mouseDownPosition.y - event.position.y;
    if (hand == Hand::none && std::abs(up) < slipOfClick)
        return RackButton::mouseDrag(event);
    hand = Hand::follows;
    pace.stopTimer();
    setLever(std::clamp(leverAtPress + up / design->lever->way, 0.0f, 1.0f));
    constexpr float middle = 0.5f;
    if (std::abs(lever - leverAtPress) > middle)
        goOver();
}

void FootSwitch::goOver()
{
    hand = Hand::isDone;
    if (onClick != nullptr)
        onClick();
    endPress(); // Automation can go on with it.
    // The news of the change comes later. If nothing has changed, the lever goes back.
    end = placeNow().isOn ? 1.0f : 0.0f;
    beginToMove();
}

void FootSwitch::mouseUp(const juce::MouseEvent& event)
{
    if (hasLever())
        mouseDrag(event); // The last movement can arrive with the release alone.
    if (std::exchange(hand, Hand::none) != Hand::none)
        setState(buttonNormal); // Or the release would be a click.
    RackButton::mouseUp(event);
    beginToMove();
}

juce::Rectangle<int> FootSwitch::fieldForHand() const
{
    if (design != nullptr && design->switchTarget)
        return *design->switchTarget - design->onField.getPosition();
    return hasLever() ? design->lever->plate - design->onField.getPosition() : getLocalBounds();
}

bool FootSwitch::hitTest(int x, int y)
{
    return RackButton::hitTest(x, y) && fieldForHand().contains(x, y);
}

void FootSwitch::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    if (design == nullptr)
        return TextButton::paintButton(g, isHovered, isPressed);
    if (design->hasSwitchInParts)
        return;
    if (isHovered)
        drawTouched(g, design->lettersOfSwitch(), fieldForHand(), isPressed);
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-design->onField.getPosition());
        g.setFont(design->fontOfButtons());
        if (const auto& key = design->powerKey) {
            const bool lit = getToggleState();
            (lit ? key->on : key->off).draw(g, design->onField.getPosition().toFloat());
            g.setFont(design->fontOfButtons(lit));
            drawOnPedal(g, design->lettersOfSwitch(), "On", design->onWord, juce::Justification::centred);
        } else if (design->slideSwitch)
            paintSlide(g, *design->slideSwitch);
        else
            paintForFoot(g, isPressed);
    }
    drawEdgesOnPedal(g, fieldForHand(), {.hasKeyboard = hasKeyboardFocus(false), .isInNote = hasPurpleEdge()});
}

void FootSwitch::paintForFoot(juce::Graphics& g, bool isPressed)
{
    if (hasLever())
        design->lever->pictures[pictureOfLever()].draw(g, design->lever->corner);
    else if (const auto& picture = isPressed ? design->switchPressed : design->switchUp)
        picture->draw(g, design->footSwitch);
    if (design->light.isEmpty())
        drawLamp(g, *design, getToggleState());
}

void FootSwitch::paintSlide(juce::Graphics& g, const PedalDesign::SlideSwitch& slide)
{
    (getToggleState() ? slide.on : slide.off).draw(g, slide.corner);
    drawOnPedal(g, design->lettersOfSwitch(), "On", slide.onWord, juce::Justification::centred);
    drawOnPedal(g, design->lettersOfSwitch(), "Off", slide.offWord, juce::Justification::centred);
}

void FootSwitch::paintOverChildren(juce::Graphics& g)
{
    if (design == nullptr)
        RackButton::paintOverChildren(g);
}

} // namespace iconsequence::mixer
