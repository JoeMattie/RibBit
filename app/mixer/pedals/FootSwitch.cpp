#include "FootSwitch.h"

namespace iconsequence::mixer {

void FootSwitch::standOn(std::shared_ptr<const PedalDesign> pedal)
{
    design = std::move(pedal);
    repaint();
}

void FootSwitch::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    if (design == nullptr)
        return TextButton::paintButton(g, isHovered, isPressed);
    if (isHovered)
        drawTouched(g, design->lettersOfSwitch(), getLocalBounds(), isPressed);
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-design->onField.getPosition());
        const bool isOn = getToggleState();
        (isPressed ? design->switchPressed : design->switchUp).draw(g, design->footSwitch);
        (isOn ? design->lampOn : design->lampOff).draw(g, design->lamp);
        g.setFont(design->fontOfButtons());
        const auto word = isOn ? "On" : "Off";
        drawOnPedal(g, design->lettersOfSwitch(), word, design->onWord, juce::Justification::centredLeft);
    }
    if (hasKeyboardFocus(false))
        drawFocusOnPedal(g, getLocalBounds());
}

void FootSwitch::paintOverChildren(juce::Graphics& g)
{
    if (design == nullptr)
        RackButton::paintOverChildren(g);
    else if (hasPurpleEdge())
        drawInNoteOnPedal(g, getLocalBounds());
}

} // namespace iconsequence::mixer
