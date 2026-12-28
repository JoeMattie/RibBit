#pragma once

#include "TrackStrip.h"
#include "synth/mix/Mixer.h"

namespace iconsequence::mixer {

// The part of the mixer over the grid: the strips of all tracks and Master, with the names of the places of the rack
// beside the sends. The picture of one effect can take the place of the sends to all others.
class MixerBoard final : public juce::Component {
public:
    MixerBoard();

    void show(const Song&);
    void showVolumes(const Song&); // Only the volumes, MUTE and SOLO. Automation can move them, and nothing else here.
    void showMeters(const MeterPlaces&);
    void showPicture(juce::Component&, int place); // Of the effect in this place.
    void showAllSends();                           // Takes the picture away.
    void forgetInput(); // For another song, which a drag or a half typed number was not meant for.

    // Whether the names of the places lead to their effects. They need to only while not all of these are in view.
    void linkNames(bool);
    std::function<void(int place)> onShowEffect = [](int) {};

    const juce::OwnedArray<TrackStrip>& strips() const { return tracks; }
    VolumeControl& masterStrip() { return master; }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    // Lies over the name of a place, which the board draws.
    class NameLink final : public juce::Button {
    public:
        explicit NameLink(int number);
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    };

    juce::OwnedArray<TrackStrip> tracks;
    juce::OwnedArray<NameLink> links;
    VolumeControl master;
    EffectPlaces shownEffects;
    juce::Component* picture = nullptr;
    int placeOfPicture = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerBoard)
};

} // namespace iconsequence::mixer
