#include "PedalButton.h"

namespace iconsequence::mixer {

PedalButton::PedalButton(const juce::String& text, const juce::String& whatItDoes, bool isOneOfSeveral,
                         std::shared_ptr<const PedalDesign> designToUse, size_t placeOnPedal)
    : RackButton(text, whatItDoes, isOneOfSeveral), design(std::move(designToUse)), index(placeOnPedal)
{
}

void PedalButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto& [field, face] = design->buttons[index];
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-field.getPosition()); // From here on, places are those on the pedal.
        (getToggleState() ? design->buttonOn : design->buttonOff).value().draw(g, face.getPosition());
        const auto inside = face.getSmallestIntegerContainer();
        if (isHovered)
            drawTouched(g, design->letters, inside, isPressed);
        g.setFont(look::font::label());
        drawOnPedal(g, design->letters, getButtonText(), inside, juce::Justification::centred);
    }
    if (hasKeyboardFocus(false))
        drawFocusOnPedal(g, getLocalBounds());
}

void PedalButton::paintOverChildren(juce::Graphics& g)
{
    if (hasPurpleEdge())
        drawInNoteOnPedal(g, getLocalBounds());
}

} // namespace iconsequence::mixer
