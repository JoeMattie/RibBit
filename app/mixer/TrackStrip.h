#pragma once

#include "../controls/MeantSwitch.h"
#include "EffectSettings.h"
#include "SliderBox.h"
#include "VolumeControl.h"

namespace iconsequence::mixer {

// Stands beside the name of a track that MUTE or SOLO silences.
class SilentSign final : public juce::Component, public juce::SettableTooltipClient {
public:
    void paint(juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
};

// What a click on MUTE or SOLO changes: the song or an automation note, and from which state.
struct SwitchPlace {
    std::optional<Identity> song{};
    std::optional<AutomationNoteAt> note{};
    bool isOn = false;

    bool operator==(const SwitchPlace&) const = default;
};

// The strip of one track: what it sends to each place of the rack, and under that its volume, with MUTE and SOLO under
// the number.
class TrackStrip final : public VolumeControl {
public:
    // The number counts from 1, as on screen.
    explicit TrackStrip(int number);

    // The last one says why MUTE or SOLO silences the track. It is empty while the track can be heard.
    void show(const TrackSettings&, const juce::String& whySilent);
    // Nothing can be sent to an empty place.
    void showEffects(const EffectPlaces&);
    // Without a place, the sends to all of them. The only one stands right above the fader, with the name of the track
    // over it, and the space above that stays free.
    void showOnlySendTo(std::optional<int> place);
    // The same as showInNote() for the two buttons.
    void showSwitchesInNote(bool isMuteInNote, bool isSoloInNote);
    void forgetInput();

    // A button was pressed. It only lights up or goes out when show() says so.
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

    const juce::OwnedArray<SliderBox>& sendBoxes() const { return sends; } // One for each place.

    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

    // From the top of one send to the next, how much of the strip lies above the first, and what all of them take.
    static constexpr int sendStep = 25;
    static constexpr int aboveSends = 18;
    static constexpr int spaceForSends = effectPlaceCount * sendStep + 12;
    // How much stays free above a single send and the name.
    static constexpr int aboveOnlySend = (effectPlaceCount - 1) * sendStep;

private:
    void addSends();
    void explainSend(int place);
    void add(juce::TextButton&, look::ColourName whenOn, look::ColourName wordWhenOn, const juce::String& name);
    void describeSwitches();

    juce::OwnedArray<SliderBox> sends;
    std::optional<int> onlyPlace;
    std::array<const EffectKind*, effectPlaceCount> shownKinds{}; // Null for an empty place.
    MeantSwitch<juce::TextButton, SwitchPlace> mute{"MUTE"};
    MeantSwitch<juce::TextButton, SwitchPlace> solo{"SOLO"};
    SilentSign silentSign;
    bool isMuteInNote = false, isSoloInNote = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackStrip)
};

} // namespace iconsequence::mixer
