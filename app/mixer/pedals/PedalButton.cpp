#include "PedalButton.h"

namespace iconsequence::mixer {

PedalButton::PedalButton(const juce::String& text, const juce::String& whatItDoes, bool isOneOfSeveral,
                         std::shared_ptr<const PedalDesign> designToUse, size_t placeOnPedal)
    : RackButton(text, whatItDoes, isOneOfSeveral), design(std::move(designToUse)), index(placeOnPedal)
{
}

void PedalButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto& [field, face, ownOn, ownOff] = design->buttons[index];
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-field.getPosition()); // From here on, places are those on the pedal.
        const bool isOn = getToggleState();
        const auto& own = isOn ? ownOn : ownOff;
        (own ? own : isOn ? design->buttonOn : design->buttonOff).value().draw(g, face.getPosition());
        const auto& letters = design->lettersOfButton(isOn);
        const auto inside = face.getSmallestIntegerContainer();
        if (isHovered)
            drawTouched(g, letters, inside, isPressed);
        g.setFont(design->fontOfButtons(isOn));
        g.addTransform(juce::AffineTransform::translation(0, isOn ? -design->litWordHigher : 0));
        drawOnPedal(g, letters, getButtonText(), inside, juce::Justification::centred);
    }
    drawEdgesOnPedal(g, getLocalBounds(), {.hasKeyboard = hasKeyboardFocus(false), .isInNote = hasPurpleEdge()});
}

} // namespace iconsequence::mixer
