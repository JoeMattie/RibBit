#include "MixerButton.h"
#include "MixerPanel.h"

namespace iconsequence {

MixerButton::MixerButton(AppContext& contextToUse)
    : ToolButton("", "Mixer", "Mixer", "The volume of every track, with MUTE and SOLO, and of the whole song"),
      context(contextToUse)
{
    setOn(false);
    onClick = [this] { openOrClose(); };
}

MixerButton::~MixerButton()
{
    if (mixer != nullptr)
        mixer->removeComponentListener(this);
}

void MixerButton::openOrClose()
{
    if (mixer != nullptr) {
        const bool wasCovered = context.workspace.isGridCovered();
        context.panels.closePanel();
        if (wasCovered) {
            context.workspace.showSide(PatternSide::notes);
            return;
        }
    }
    auto panel = std::make_unique<MixerPanel>(context, shelfPositions);
    panel->addComponentListener(this);
    mixer = panel.get();
    setOn(true);
    context.panels.openPanel("Mixer", std::move(panel));
}

void MixerButton::componentBeingDeleted(juce::Component&)
{
    mixer = nullptr;
    setOn(false);
}

void MixerButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    paintBody(g, isHovered, isPressed);
    if (!hasKeyboardFocus(false)) { // The ring around the focused control is more important.
        constexpr float edge = 2.0f;
        g.setColour(look::colour::mixerGreen);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(edge / 2), look::size::corner, edge);
    }
    if (getHeight() <= look::size::touchTarget) {
        {
            juce::Graphics::ScopedSaveState save(g);
            g.addTransform(juce::AffineTransform::scale(0.55f, 0.4f).translated(static_cast<float>(getWidth()) * 0.225f, 0.0f));
            paintFaders(g);
        }
        g.setColour(getToggleState() ? look::colour::textOnActive : look::colour::mixerWord);
        g.setFont(look::font::label());
        g.drawText(getButtonText(), getLocalBounds().removeFromBottom(18), juce::Justification::centred);
        return;
    }
    paintFaders(g);

    constexpr int wordHeight = 28;
    g.setColour(getToggleState() ? look::colour::textOnActive : look::colour::mixerWord);
    g.setFont(look::font::readout());
    g.drawText(getButtonText(), getLocalBounds().removeFromBottom(wordHeight).withTrimmedBottom(4),
               juce::Justification::centred, false);
}

void MixerButton::paintFaders(juce::Graphics& g) const
{
    struct Fader {
        juce::Colour colour;
        float knob; // The middle of it, from the top of the button.
    };
    const std::array faders{Fader{look::colour::mixerGreen, 28.0f}, Fader{look::colour::mixerPink, 43.0f},
                            Fader{look::colour::mixerGreen, 21.0f}, Fader{look::colour::mixerWhite, 35.0f}};
    constexpr float top = 13.0f, bottom = 61.0f, between = 17.0f, line = 3.0f, knobWidth = 13.0f, knobHeight = 8.5f;

    const bool isOn = getToggleState();
    const auto rail = isOn ? look::colour::textOnActive.withAlpha(0.35f) : look::colour::page;
    auto middle = static_cast<float>(getWidth()) / 2 - between * 1.5f;
    for (const auto& [colour, knob] : faders) {
        g.setColour(rail);
        g.fillRoundedRectangle(middle - line / 2, top, line, bottom - top, line / 2);
        g.setColour(isOn ? look::colour::textOnActive : colour);
        g.fillRoundedRectangle(middle - line / 2, knob, line, bottom - knob, line / 2);
        g.fillRoundedRectangle(middle - knobWidth / 2, knob - knobHeight / 2, knobWidth, knobHeight, 2.0f);
        middle += between;
    }
}

} // namespace iconsequence
