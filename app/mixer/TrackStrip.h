#pragma once

#include "EffectSettings.h"
#include "SliderBox.h"
#include "SwitchedStrip.h"

namespace iconsequence::mixer {

// Stands beside the name of a track that MUTE or SOLO silences.
class SilentSign final : public juce::Component, public juce::SettableTooltipClient {
public:
    void paint(juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
};

// The strip of one track: what it sends to each place of the rack, and under that its volume, with MUTE and SOLO under
// the number.
class TrackStrip final : public SwitchedStrip {
public:
    // The number counts from 1, as on screen.
    explicit TrackStrip(int number);

    // The last one says why MUTE or SOLO silences the track. It is empty while the track can be heard.
    void show(const TrackSettings&, const juce::String& whySilent);
    // Nothing can be sent to an empty place.
    void showEffects(const Song&);
    // Without a place, the sends to all of them. The only one stands right above the fader, with the name of the track
    // over it, and the space above that stays free. Nobody sends anything to a place of Master.
    void showOnlySendTo(std::optional<int> place);
    void forgetInput();

    const juce::OwnedArray<SliderBox>& sendBoxes() const { return sends; } // One for each place.

    static constexpr int widthOfTrack = width - 1; // Four of them leave room for the outline around them.

    class TrackNumber final : public juce::Button {
    public:
        explicit TrackNumber(int number) : Button(juce::String(number)) {}
        void paintButton(juce::Graphics&, bool hovered, bool pressed) override;
    };
    TrackNumber writeTrack;

    void resized() override;

private:
    void addSends();
    void explainSend(int place);

    juce::OwnedArray<SliderBox> sends;
    std::optional<int> onlyPlace;
    struct Shown {
        const EffectKind* kind = nullptr; // Null for an empty place.
        const char* whatTracksDo = "";

        friend bool operator==(const Shown&, const Shown&) = default;
    };
    std::array<Shown, effectPlaceCount> shownEffects{};
    SilentSign silentSign;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackStrip)
};

} // namespace iconsequence::mixer
