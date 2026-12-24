#include "ToolButton.h"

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
    if (icon == newIcon && getTitle() == fullName)
        return;
    icon = newIcon;
    setButtonText(label);
    setWords(fullName, explanation);
    repaint();
}

void ToolButton::setOn(bool isOn, juce::Colour colourWhenOn)
{
    if (std::exchange(fillWhenOn, colourWhenOn) != colourWhenOn)
        repaint();
    setToggleable(true);
    setToggleState(isOn, juce::dontSendNotification);
}

void ToolButton::setWords(const juce::String& fullName, const juce::String& explanation)
{
    setTitle(fullName);
    setTooltip(explanation.isEmpty() ? fullName : fullName + ". " + explanation);
    setMouseClickGrabsKeyboardFocus(false);
}

void ToolButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const bool isOn = getToggleState();
    getLookAndFeel().drawButtonBackground(g, *this, isOn ? fillWhenOn : look::colour::control, isHovered, isPressed);

    constexpr float disabledStrength = 0.4f;
    const auto ink = isOn ? look::colour::textOnActive : look::colour::text;
    g.setColour(ink.withMultipliedAlpha(isEnabled() ? 1.0f : disabledStrength));

    auto area = getLocalBounds().reduced(3, 4);
    constexpr int labelHeight = 14;
    g.setFont(look::font::label());
    g.drawFittedText(getButtonText(), area.removeFromBottom(labelHeight), juce::Justification::centred, 1);

    if (icon)
        drawIcon(g, *icon, area.toFloat());
    else {
        g.setFont(look::font::readout());
        g.drawText(letters, area, juce::Justification::centred, false);
    }

    // Says "on" to anyone who cannot tell the two fills apart.
    if (isOn)
        g.fillRect(getLocalBounds().removeFromTop(4).withTrimmedTop(2).reduced(10, 0));
}

} // namespace iconsequence
