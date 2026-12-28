#include "EditButton.h"

namespace iconsequence::mixer {

void EditButton::standOn(std::shared_ptr<const PedalDesign> pedal)
{
    design = std::move(pedal);
    repaint();
}

void EditButton::showInNote(bool isInNoteNow)
{
    if (std::exchange(isChangedByNote, isInNoteNow) != isInNoteNow)
        repaint();
}

void EditButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    if (design == nullptr) {
        TextButton::paintButton(g, isHovered, isPressed);
        if (isInNote())
            look::drawInNote(g, getLocalBounds());
        return;
    }
    const auto& hatch = design->hatch.value();
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-hatch.field.getPosition()); // From here on, places are those on the pedal.
        (isPressed || getToggleState() ? hatch.pressed : hatch.up).draw(g, hatch.corner);
        if (isHovered)
            drawTouched(g, design->letters, hatch.face, isPressed);
        g.setFont(look::font::label());
        drawOnPedal(g, design->letters, getButtonText(), hatch.face, juce::Justification::centred);
    }
    if (hasKeyboardFocus(false))
        drawFocusOnPedal(g, getLocalBounds());
    if (isInNote())
        drawInNoteOnPedal(g, getLocalBounds());
}

void GlassButton::standOn(std::shared_ptr<const PedalDesign> pedal)
{
    design = std::move(pedal);
    repaint();
}

juce::Rectangle<int> GlassButton::placeOnPedal() const
{
    constexpr int roomForEdge = 3, roomForFocus = 7;
    const int room = design->hatch ? roomForEdge : roomForFocus; // With a hatch, that one has the keyboard.
    return design->glass.getBounds().getSmallestIntegerContainer().expanded(room);
}

juce::Path GlassButton::glass() const
{
    auto here = design->glass;
    here.applyTransform(juce::AffineTransform::translation(-placeOnPedal().getPosition().toFloat()));
    return here;
}

bool GlassButton::hitTest(int x, int y)
{
    return design != nullptr && glass().contains(juce::Point{x, y}.toFloat());
}

// The light below it stays in view.
void GlassButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    if (design == nullptr)
        return;
    const auto here = glass();
    if (isHovered) {
        g.setColour(juce::Colours::white.withAlpha(isPressed ? 0.2f : 0.1f));
        g.fillPath(here);
    }
    if (getToggleState())
        drawEdgeOnPedal(g, here, look::colour::active);
    if (hasKeyboardFocus(false)) {
        constexpr float outsideEdge = 4; // Both can be there at the same time.
        auto around = here;
        around.applyTransform(here.getTransformToScaleToFit(here.getBounds().expanded(outsideEdge), false));
        drawEdgeOnPedal(g, around, look::colour::focus);
    }
}

} // namespace iconsequence::mixer
