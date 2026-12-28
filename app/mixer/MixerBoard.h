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
    void showMeters(const MeterPlaces&);
    void showPicture(juce::Component&, int place); // Of the effect in this place.
    void showAllSends();                           // Takes the picture away.
    void forgetInput(); // For another song, which a drag or a half typed number was not meant for.

    const juce::OwnedArray<TrackStrip>& strips() const { return tracks; }
    VolumeControl& masterStrip() { return master; }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    juce::OwnedArray<TrackStrip> tracks;
    VolumeControl master;
    EffectPlaces shownEffects;
    juce::Component* picture = nullptr;
    int placeOfPicture = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerBoard)
};

} // namespace iconsequence::mixer
