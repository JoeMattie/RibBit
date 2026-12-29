#include "ToolButton.h"
#include "Workspace.h"

namespace iconsequence {

ToolButton::ToolButton(Icon iconToShow, const juce::String& label, const juce::String& fullName,
                       const juce::String& explanation)
    : Button(label), icon(iconToShow)
{
    setWords(fullName, explanation);
}

ToolButton::ToolButton(const juce::String& lettersToShow, const juce::String& label, const juce::String& fullName,
                       const juce::String& explanation)
    : Button(label), letters(lettersToShow)
{
    setWords(fullName, explanation);
}

void ToolButton::change(Icon newIcon, const juce::String& label, const juce::String& fullName,
                        const juce::String& explanation)
{
    const bool looksTheSame = icon == newIcon && getButtonText() == label;
    setWords(fullName, explanation);
    if (looksTheSame)
        return;
    icon = newIcon;
    setButtonText(label);
    repaint();
}

void ToolButton::setSignColour(look::ColourName colour)
{
    signColour = colour;
    repaint();
}

void ToolButton::setColourWhenOn(look::ColourName colour)
{
    colourWhenOn = colour;
    repaint();
}

void ToolButton::setLampColour(look::ColourName colour)
{
    lampColour = colour;
    repaint();
}

void ToolButton::setLitColours(look::ColourName fill, look::ColourName inkOnIt)
{
    if (litFill == fill && litInk == inkOnIt)
        return;
    litFill = fill;
    litInk = inkOnIt;
    repaint();
}

void ToolButton::setOn(bool isOn)
{
    setToggleable(true);
    setToggleState(isOn, juce::dontSendNotification);
}

void ToolButton::setMargins(juce::BorderSize<int> newMargins)
{
    margins = newMargins;
    repaint();
}

void ToolButton::setWords(const juce::String& fullName, const juce::String& explanation)
{
    setTitle(fullName);
    setTooltip(explanation.isEmpty() ? fullName : fullName + ". " + explanation);
    setMouseClickGrabsKeyboardFocus(false);
}

void ToolButton::mouseUp(const juce::MouseEvent& event)
{
    endedPresses.letGo(*this, event.source);
    Button::mouseUp(event);
}

// Also comes again and again while a button is held that repeats.
void ToolButton::internalClickCallback(const juce::ModifierKeys& keys)
{
    if (!endedPresses.isAnyHeld())
        Button::internalClickCallback(keys);
}

juce::String ToolButton::getTooltip()
{
    const auto key = keyNow();
    const auto text = Button::getTooltip() + (key.isEmpty() ? juce::String{} : " (" + key + ")");
    return isEnabled() || neededFirst.isEmpty() ? text : text + ". " + neededFirst;
}

std::optional<look::ColourName> ToolButton::signColourNow() const
{
    if (!isEnabled())
        return std::nullopt;
    return getToggleState() ? colourWhenOn : signColour;
}

std::optional<look::ColourName> ToolButton::pictureColour() const
{
    return lampColour && isEnabled() && !isLit() ? lampColour : signColourNow();
}

look::ColourName ToolButton::ink() const
{
    return isLit() && !lampColour ? litInk : &look::Skin::text;
}

void ToolButton::paintBody(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto fill = isLit() ? lampColour.value_or(litFill) : &look::Skin::control;
    look::drawButtonBody(g, *this, drawnBounds(), look::colourOf(fill),
                         look::colourOf(signColourNow().value_or(&look::Skin::outline)), isHovered, isPressed);

    // Says "on" to anyone who cannot tell the two fills apart.
    if (getToggleState()) {
        g.setColour(look::colourOf(signColourNow().value_or(ink())));
        g.fillRect(drawnBounds().removeFromTop(4).withTrimmedTop(2).reduced(10, 0));
    }
}

void ToolButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    paintBody(g, isHovered, isPressed);

    constexpr float disabledStrength = 0.4f;
    g.setColour(look::colourOf(ink()).withMultipliedAlpha(isEnabled() ? 1.0f : disabledStrength));

    auto area = drawnBounds().reduced(3, 4);
    constexpr int labelHeight = 14;
    if (getButtonText().isNotEmpty()) {
        g.setFont(look::font::label());
        g.drawFittedText(getButtonText(), area.removeFromBottom(labelHeight), juce::Justification::centred, 1);
    }

    if (const auto colour = pictureColour())
        g.setColour(look::colourOf(*colour));
    if (icon)
        drawIcon(g, *icon, area.toFloat());
    else {
        g.setFont(look::font::readout());
        g.drawText(letters, area, juce::Justification::centred, false);
    }
}

std::function<void()> unlessDragging(const Workspace& workspace, std::function<void()> action)
{
    return [&workspace, act = std::move(action)] {
        if (!workspace.isDragging())
            act();
    };
}

juce::String neededToReachNotes(const Workspace& workspace)
{
    return workspace.isGridCovered() ? "Close the Mixer first" : "";
}

} // namespace iconsequence
