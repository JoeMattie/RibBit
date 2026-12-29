#include "SwitchedStrip.h"

namespace iconsequence::mixer {

SwitchedStrip::GlassSwitch::GlassSwitch(const juce::String& text, GlassSign& glassToUse)
    : juce::TextButton(text), glass(glassToUse)
{
}

void SwitchedStrip::GlassSwitch::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto bounds = look::drawnPart(*this);
    const bool isLit = getToggleState();
    glass.paint(g, bounds, isLit);

    if (isHovered || isPressed) {
        g.setColour(juce::Colours::white.withAlpha(isPressed ? 0.22f : 0.10f));
        g.fillRoundedRectangle(bounds.toFloat(), 5.5f);
    }
    if (hasKeyboardFocus(false)) {
        const auto ring = isLit ? juce::Colour::fromRGB(26, 22, 15) : juce::Colours::white;
        g.setColour(ring);
        g.drawRoundedRectangle(bounds.toFloat().reduced(look::size::focusRing / 2.0f), 5.5f, look::size::focusRing);
    }

    g.setColour(glass.wordColour(isLit).withMultipliedAlpha(isEnabled() ? 1.0f : 0.6f));
    g.setFont(look::font::label().withHeight(12.2f).boldened());
    g.drawFittedText(getButtonText(), bounds.reduced(3, 2), juce::Justification::centred, 1, 0.85f);
}

SwitchedStrip::SwitchedStrip(const juce::String& label, const juce::String& name, Volume usual,
                             const juce::String& muted, const juce::String& soloed, GlassSign& glassToUse,
                             VolumeFader::Appearance appearance)
    : VolumeControl(label, name + " volume", usual, appearance),
      switchGlass(glassToUse),
      whatMuteDoes("Silences " + muted + "."),
      whatSoloDoes("Only " + soloed + " are heard, and of those only the ones that are not muted.")
{
    setTitle(name);
    add(mute, name + " mute");
    add(solo, name + " solo");
    describeSwitches();
    mute.placeNow = [this] { return placeOfMute(); };
    solo.placeNow = [this] { return placeOfSolo(); };
    mute.keepStill = [this] { return keepMuteStill(); };
    solo.keepStill = [this] { return keepSoloStill(); };
    mute.onClick = [this] {
        if (mute.isStillMeant())
            onMute();
    };
    solo.onClick = [this] {
        if (solo.isStillMeant())
            onSolo();
    };
    mute.rightClick.action = [this] { return onRightClickMute(); };
    solo.rightClick.action = [this] { return onRightClickSolo(); };
}

void SwitchedStrip::add(GlassSwitch& button, const juce::String& name)
{
    button.setTitle(name);
    button.setToggleable(true); // Screen readers say whether it is on.
    button.setMouseClickGrabsKeyboardFocus(false);
    look::setSmallWords(button);
    addAndMakeVisible(button);
}

void SwitchedStrip::showSwitches(bool isMuted, bool isSolo)
{
    const bool changed = (mute.getToggleState() != isMuted) || (solo.getToggleState() != isSolo);
    mute.setToggleState(isMuted, juce::dontSendNotification);
    solo.setToggleState(isSolo, juce::dontSendNotification);
    if (changed)
        onNewLight();
}

void SwitchedStrip::paintLight(juce::Graphics& g)
{
    for (auto* button : {static_cast<juce::TextButton*>(&mute), static_cast<juce::TextButton*>(&solo)})
        if (button->isVisible() && button->getToggleState())
            switchGlass.paintLightAround(g, look::drawnPart(*button) + button->getPosition(), button->getAlpha());
}

void SwitchedStrip::showSwitchesInNote(bool isMuteInNoteNow, bool isSoloInNoteNow)
{
    const bool wasOther = std::exchange(isMuteInNote, isMuteInNoteNow) != isMuteInNoteNow;
    if (std::exchange(isSoloInNote, isSoloInNoteNow) == isSoloInNoteNow && !wasOther)
        return;
    describeSwitches();
    repaint();
}

void SwitchedStrip::describeSwitches()
{
    const auto explain = [](juce::TextButton& button, const juce::String& explanation, bool isChangedByNote) {
        button.setTooltip(button.getTitle() + ". " + explanation + (isChangedByNote ? howToTakeOutOfNote : ""));
    };
    explain(mute, whatMuteDoes, isMuteInNote);
    explain(solo, whatSoloDoes, isSoloInNote);
}

void SwitchedStrip::paintOverChildren(juce::Graphics& g)
{
    VolumeControl::paintOverChildren(g);
    if (isMuteInNote)
        look::drawInNote(g, look::drawnPart(mute) + mute.getPosition());
    if (isSoloInNote)
        look::drawInNote(g, look::drawnPart(solo) + solo.getPosition());
}

// Each button takes all the space around it, because it is drawn narrower than a finger.
void SwitchedStrip::resized()
{
    placeFader(spaceAboveDeck);
    auto area = spaceUnderNumber();
    const auto soloSpace = area.removeFromBottom(area.getHeight() / 2);
    const auto muteSpace = area;

    const auto place = [](juce::TextButton& button, juce::Rectangle<int> space, int bottomMargin) {
        button.setBounds(space);
        const int extra = std::max(0, space.getHeight() - look::size::touchTarget);
        const int bottom = std::min(bottomMargin, extra);
        const int top = extra - bottom;
        look::setMargins(button, {top, 0, bottom, besideStrip});
    };
    // Leaves 7u below the % box, 6u between MUTE and SOLO, and 1u above the hole bottom (matching draw-hole-glass.py).
    place(mute, muteSpace, 2);
    place(solo, soloSpace, 4);
}

} // namespace iconsequence::mixer
