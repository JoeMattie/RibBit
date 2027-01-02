#include "SwitchedStrip.h"

namespace iconsequence::mixer {

SwitchedStrip::GlassSwitch::GlassSwitch(const juce::String& text, RaisedDeck::SideButtonKind kindToUse)
    : juce::TextButton(text), kind(kindToUse)
{
}

void SwitchedStrip::GlassSwitch::setFlank(RaisedDeck::FlankGeometry flankInButton)
{
    flank = flankInButton;
}

void SwitchedStrip::GlassSwitch::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    if (flank.plateH <= 0.0f)
        return;
    RaisedDeck::paintSideButton(g, flank, kind, getToggleState(), isHovered, isPressed, hasKeyboardFocus(false),
                                isEnabled());
}

SwitchedStrip::SwitchedStrip(const juce::String& label, const juce::String& name, Volume usual,
                             const juce::String& muted, const juce::String& soloed, RaisedDeck::ChannelSlot slot)
    : VolumeControl(label, name + " volume", usual, slot),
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

void SwitchedStrip::setDimmed(bool shouldDim)
{
    if (std::exchange(dimmed, shouldDim) != shouldDim)
        repaint();
}

void SwitchedStrip::paintLight(juce::Graphics& g)
{
    const auto flank = flankInStrip();
    if (dimmed) {
        const juce::Graphics::ScopedSaveState restore{g};
        // A lighter shade keeps the cyan letters readable. Lit switches keep their glow.
        g.setColour(juce::Colours::black.withAlpha(0.22f));
        for (const auto* button : {&mute, &solo}) {
            const auto glass = look::drawnPart(*button) + button->getPosition();
            if (button->getToggleState())
                g.excludeClipRegion(glass.expanded(3));
            else {
                g.fillRect(glass);
                g.excludeClipRegion(glass);
            }
        }
        g.setColour(juce::Colours::black.withAlpha(0.52f));
        g.fillRect(getLocalBounds().withTop(labelRow().getBottom()));
    }
    if (mute.isVisible() && mute.getToggleState())
        RaisedDeck::paintSideButtonGlow(g, flank, RaisedDeck::SideButtonKind::mute, mute.getAlpha());
    if (solo.isVisible() && solo.getToggleState())
        RaisedDeck::paintSideButtonGlow(g, flank, RaisedDeck::SideButtonKind::solo, solo.getAlpha());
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
    if (!slider->isVisible())
        return;
    VolumeControl::paintOverChildren(g);
    const auto flank = flankInStrip();
    if (isMuteInNote)
        RaisedDeck::paintSideInNoteOutline(g, flank, RaisedDeck::muteV0Rel, RaisedDeck::muteV1Rel);
    if (isSoloInNote)
        RaisedDeck::paintSideInNoteOutline(g, flank, RaisedDeck::soloV0Rel, RaisedDeck::soloV1Rel);
}

// Each button takes all the flank space around its pocket so a finger can hit it comfortably while the visual glass
// button aligns sub-pixel accurately inside its hand-painted pocket.
void SwitchedStrip::resized()
{
    placeFader(spaceAboveDeck, true);
    mute.setVisible(slider->isVisible());
    solo.setVisible(slider->isVisible());
    if (!slider->isVisible())
        return;
    const auto flank = flankInStrip();
    const int splitX = sideColumnWidth();
    const int muteTop = number.getBottom();
    const auto glass = flank.bandBounds(RaisedDeck::muteV0Rel, RaisedDeck::muteV1Rel);
    const int soloTop = glass.getSmallestIntegerContainer().getBottom();

    mute.setBounds(0, muteTop, splitX, std::max(look::size::touchTarget, soloTop - muteTop));
    solo.setBounds(0, soloTop, splitX, std::max(look::size::touchTarget, getHeight() - soloTop));

    const auto bindSwitch = [&](GlassSwitch& button, float v0Rel, float v1Rel) {
        auto localFlank = flank;
        localFlank.xa -= static_cast<float>(button.getX());
        localFlank.xb -= static_cast<float>(button.getX());
        localFlank.plateTop -= static_cast<float>(button.getY());
        button.setFlank(localFlank);

        const auto band = localFlank.bandBounds(v0Rel, v1Rel).toNearestInt();
        const int left = juce::jlimit(0, button.getWidth(), band.getX());
        const int top = juce::jlimit(0, button.getHeight(), band.getY());
        const int right = juce::jlimit(0, button.getWidth() - left, button.getWidth() - band.getRight());
        const int bottom = juce::jlimit(0, button.getHeight() - top, button.getHeight() - band.getBottom());
        look::setMargins(button, {top, left, bottom, right});
    };
    bindSwitch(mute, RaisedDeck::muteV0Rel, RaisedDeck::muteV1Rel);
    bindSwitch(solo, RaisedDeck::soloV0Rel, RaisedDeck::soloV1Rel);
}

} // namespace iconsequence::mixer
