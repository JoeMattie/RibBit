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
        g.setFont(design->fontOfButtons());
        if (design->slideSwitch)
            paintSlide(g, *design->slideSwitch);
        else
            paintForFoot(g, isPressed);
    }
    drawEdgesOnPedal(g, getLocalBounds(), {.hasKeyboard = hasKeyboardFocus(false), .isInNote = hasPurpleEdge()});
}

void FootSwitch::paintForFoot(juce::Graphics& g, bool isPressed)
{
    const bool isOn = getToggleState();
    (isPressed ? design->switchPressed : design->switchUp).value().draw(g, design->footSwitch);
    (isOn ? design->lampOn : design->lampOff).draw(g, design->lamp);
    const auto word = isOn ? "On" : "Off";
    drawOnPedal(g, design->lettersOfSwitch(), word, design->onWord, juce::Justification::centredLeft);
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
