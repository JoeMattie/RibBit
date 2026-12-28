#include "PedalButton.h"

namespace iconsequence::mixer {

PedalButton::PedalButton(const juce::String& text, std::shared_ptr<const PedalDesign> designToUse, size_t placeOnPedal)
    : TextButton(text), design(std::move(designToUse)), index(placeOnPedal)
{
}

void PedalButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto& [field, face] = design->buttons[index];
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-field.getPosition()); // From here on, places are those on the pedal.
        const bool isOn = getToggleState();
        (isOn ? design->buttonOn : design->buttonOff).value().draw(g, face.getPosition());
        const auto& letters = design->lettersOfButton(isOn);
        const auto inside = face.getSmallestIntegerContainer();
        if (isHovered)
            drawTouched(g, letters, inside, isPressed);
        g.setFont(look::font::label());
        drawOnPedal(g, letters, getButtonText(), inside, juce::Justification::centred);
    }
    if (hasKeyboardFocus(false))
        drawFocusOnPedal(g, getLocalBounds());
}

} // namespace iconsequence::mixer
