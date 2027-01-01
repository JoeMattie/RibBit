#pragma once

#include "SwitchPlace.h"
#include "VolumeControl.h"
#include "core/model/Effects.h"

namespace iconsequence::mixer {

// A strip of the mixer with angled frosted-glass M and S buttons under the number: that of a track, or of four tracks
// together. Tooltips and accessibility retain the full MUTE and SOLO names.
class SwitchedStrip : public VolumeControl {
public:
    // The same as showInNote() for the two buttons.
    void showSwitchesInNote(bool isMuteInNote, bool isSoloInNote);

    void setDimmed(bool);

    // Backlit indigo glow thrown onto the surrounding chassis by lit M or S buttons. Called from
    // MixerBoard::paintOverChildren.
    void paintLight(juce::Graphics&);
    std::function<void()> onNewLight = [] {};

    // A button was pressed. It only lights up or goes out when showSwitches() says so.
    std::function<void()> onMute;
    std::function<void()> onSolo;
    // What a press of it would change. When that is something else by the release, onMute or onSolo does not come.
    std::function<SwitchPlace()> placeOfMute = [] { return SwitchPlace{}; };
    std::function<SwitchPlace()> placeOfSolo = [] { return SwitchPlace{}; };
    // The same as onRightClick for the two buttons.
    std::function<bool()> onRightClickMute = [] { return false; };
    std::function<bool()> onRightClickSolo = [] { return false; };
    // The same as keepStill for the two buttons, from the press until after the click.
    std::function<HeardControls::Token()> keepMuteStill = [] { return nullptr; };
    std::function<HeardControls::Token()> keepSoloStill = [] { return nullptr; };

    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

    // From the top of one send to the next, how much of the strip lies above the first, and what all of them take.
    static constexpr int sendStep = 25;
    static constexpr int aboveSends = 18;
    static constexpr int spaceForSends = effectPlaceCount * sendStep + 12;
    static constexpr int spaceAboveDeck = spaceForSends - 2;
    // How much stays free above a single send and the name.
    static constexpr int aboveOnlySend = (effectPlaceCount - 1) * sendStep;
    // Where a strip of this width has its sends, or the places for its own effects.
    static juce::Rectangle<int> areaOfSends(int width, int height)
    {
        const int available = std::max(0, height - aboveSends);
        return {besideStrip, aboveSends, width - 2 * besideStrip, std::min(available, effectPlaceCount * sendStep)};
    }

protected:
    // The label is what the eye sees, such as "3". The name is for screen readers and tooltips, such as "Track 3".
    // `soloed` are those that SOLO leaves to be heard.
    SwitchedStrip(const juce::String& label, const juce::String& name, Volume usual, const juce::String& muted,
                  const juce::String& soloed, RaisedDeck::ChannelSlot);

    void showSwitches(bool isMuted, bool isSolo);

private:
    class GlassSwitch : public juce::TextButton {
    public:
        GlassSwitch(const juce::String& text, RaisedDeck::SideButtonKind);

        void setFlank(RaisedDeck::FlankGeometry flankInButton);
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    private:
        const RaisedDeck::SideButtonKind kind;
        RaisedDeck::FlankGeometry flank;
    };

    void add(GlassSwitch&, const juce::String& name);
    void describeSwitches();

    const juce::String whatMuteDoes, whatSoloDoes;
    MeantSwitch<GlassSwitch, SwitchPlace> mute{"MUTE", RaisedDeck::SideButtonKind::mute};
    MeantSwitch<GlassSwitch, SwitchPlace> solo{"SOLO", RaisedDeck::SideButtonKind::solo};
    bool dimmed = false;
    bool isMuteInNote = false, isSoloInNote = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SwitchedStrip)
};

} // namespace iconsequence::mixer
