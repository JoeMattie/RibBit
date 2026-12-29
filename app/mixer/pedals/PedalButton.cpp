#include "PedalButton.h"

namespace iconsequence::mixer {

PedalButton::PedalButton(const juce::String& text, const juce::String& whatItDoes, bool isOneOfSeveral,
                         std::shared_ptr<const PedalDesign> designToUse, size_t placeOnPedal)
    : RackButton(text, whatItDoes, isOneOfSeveral), design(std::move(designToUse)), index(placeOnPedal)
{
}

void PedalButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto& button = design->buttons[index];
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-button.field.getPosition()); // From here on, places are those on the pedal.
        const bool isOn = getToggleState();
        const auto& picture = isOn ? (button.on ? *button.on : design->buttonOn.value())
                                   : (button.off ? *button.off : design->buttonOff.value());
        picture.draw(g, button.corner.value_or(button.face.getPosition()));
        const auto& letters = design->lettersOfButton(isOn);
        const auto inside = button.face.getSmallestIntegerContainer();
        if (isHovered)
            drawTouched(g, letters, inside, isPressed);
        g.setFont(design->fontOfButtons(isOn));
        g.addTransform(juce::AffineTransform::translation(0, isOn ? -design->litWordHigher : 0));
        drawOnPedal(g, letters, getButtonText(), inside, juce::Justification::centred);
    }
    drawEdgesOnPedal(g, getLocalBounds(), {.hasKeyboard = hasKeyboardFocus(false), .isInNote = hasPurpleEdge()});
}

} // namespace iconsequence::mixer
