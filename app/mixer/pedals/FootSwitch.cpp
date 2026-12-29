#include "FootSwitch.h"

namespace iconsequence::mixer {

void FootSwitch::standOn(std::shared_ptr<const PedalDesign> pedal)
{
    design = std::move(pedal);
    const bool isInParts = design != nullptr && design->hasSwitchInParts;
    setInterceptsMouseClicks(!isInParts, false);
    repaint();
}

void FootSwitch::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    if (design == nullptr)
        return TextButton::paintButton(g, isHovered, isPressed);
    if (design->hasSwitchInParts)
        return;
    if (isHovered)
        drawTouched(g, design->lettersOfSwitch(), getLocalBounds(), isPressed);
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-design->onField.getPosition());
        const bool isOn = getToggleState();
        if (const auto& picture = isPressed ? design->switchPressed : design->switchUp)
            picture->draw(g, design->footSwitch);
        if (const auto& picture = isOn ? design->lampOn : design->lampOff)
            picture->draw(g, design->lamp);
        g.setFont(design->fontOfButtons());
        const auto word = isOn ? "On" : "Off";
        drawOnPedal(g, design->lettersOfSwitch(), word, design->onWord, juce::Justification::centredLeft);
    }
    drawEdgesOnPedal(g, getLocalBounds(), {.hasKeyboard = hasKeyboardFocus(false), .isInNote = hasPurpleEdge()});
}

void FootSwitch::paintOverChildren(juce::Graphics& g)
{
    if (design == nullptr)
        RackButton::paintOverChildren(g);
}

} // namespace iconsequence::mixer
