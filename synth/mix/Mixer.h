#pragma once

#include "core/model/Song.h"
#include "synth/mix/EffectChain.h"
#include "synth/mix/EffectRack.h"
#include "synth/mix/ExtraDelay.h"
#include "synth/mix/GroupEffects.h"
#include "synth/mix/Limiter.h"
#include "synth/mix/RecentLevels.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/voices/Leftovers.h"

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <vector>

namespace iconsequence {

/// The loudest sample in a stretch of sound. 1 is full scale.
struct Levels {
    std::array<float, trackCount> tracks{}; ///< As they are heard, but for the master volume. 0 for a silent track.
    /// Of the four tracks of each row together, on the louder side, as they are heard, but for the master volume.
    std::array<float, rowCount> groups{};
    /// Of all tracks and effects, on the louder side, after the master volume. Without the metronome, and from before
    /// the limiter, so it can be above 1.
    float song = 0;
    float left = 0; ///< Of everything that is heard.
    float right = 0;
};

/// Where the faders stand, from 0 to 1. Those of a song stand on whole numbers from 0 to 100. While automation moves
/// one, it can be anywhere between them, or a slow fade would end in steps that can be heard.
struct FaderPlaces {
    std::array<float, trackCount> tracks{};
    std::array<bool, trackCount> isSilent{}; ///< By MUTE and SOLO.
    std::array<float, rowCount> groups{1, 1, 1, 1}; ///< See Song::trackGroups.
    float master = 1;

    friend bool operator==(const FaderPlaces&, const FaderPlaces&) = default;
};

FaderPlaces fadersOf(const Song& song);

/// `volume` counts from 0 to 100.
constexpr float placeOfFader(float volume)
{
    return volume / static_cast<float>(Volume::highest);
}

/// How high a meter beside each fader stands, from 0 to 1 on the scale of FaderPlaces. A sound at full level stands as
/// high as its fader does. Many sounds at once can stand higher, up to 1.
struct MeterPlaces {
    std::array<float, trackCount> tracks{};
    std::array<float, rowCount> groups{};
    float master = 0;

    friend bool operator==(const MeterPlaces&, const MeterPlaces&) = default;
};

MeterPlaces metersOf(const Levels& levels);

/// Where the click goes instead of into the song.
struct ClicksApart {
    StereoBlock block;
    int framesLater = 0; ///< Than the song comes out of the mixer, when the song still waits for another one after it.
};

/// What the metronome adds, for both sides. It has a volume of its own, because automation moves the master volume of
/// the song, and the click must not go with it.
struct MetronomeClick {
    std::span<const float> samples; ///< Empty when there is none.
    Volume volume{Volume::highest};
    std::optional<ClicksApart> apart = std::nullopt;
};

/// What the mixer goes by.
struct MixSettings {
    FaderPlaces faders;
    HeardRack rack;
    double stepFrames; ///< The length of a step now, for the effects.
    HeardMaster masterEffects{};
    HeardGroups groupEffects{};
    std::optional<PlaceInPattern> place = std::nullopt; ///< See EffectRack::filter(). Also for Master.
    SidechainNotes notes{};      ///< Also for Master.
    bool fadersAreQuick = false; ///< To get there just before a step. See Mixer::framesOfQuickMoves().
    EffectsOnScreen onScreen{}; ///< It changes nothing of the sound.
};

/// Looks at each effect that is wanted, in the order in which they are heard.
template <typename Look>
void forEachEffect(const MixSettings& settings, Look look)
{
    std::ranges::for_each(settings.rack.effects, look);
    for (const HeardGroup& group : settings.groupEffects)
        std::ranges::for_each(group, look);
    std::ranges::for_each(settings.masterEffects, look);
}

/// Who keeps the result at or below -1 dBFS. When several mixes are added together, only the sum can be limited.
enum class Limiting { byMixer, byCaller };

/// Applies MUTE, SOLO and the track volumes, and after the effects that the tracks go through come those that they send
/// a copy to. Then the groups, with what goes there, get their effects and volumes. All that is left goes together
/// through the effects of Master, and gets the master volume and the limiter. Safe on the sound thread, apart from the
/// constructor and makeRoomFor().
///
/// What a track sends to an effect has the volume of its group in it, but has not gone through the effects of the
/// group. When it comes back to the same group, that volume counts only there. A compressor that listens to a track
/// gets it as it comes in here, before all of that.
class Mixer {
public:
    Mixer(double sampleRate, int mostFrames, Limiting limiting = Limiting::byMixer);

    /// See EffectChain::makeRoomFor(). It is for the effects of all racks.
    void makeRoomFor(const Song& song);

    /// Replaces what is in `out`. All blocks have the same length, `mostFrames` at most. `tracks` get their faders and
    /// filters, and stay like that. `earlier` is what each track still plays of a song that was open before. It has its
    /// faders in it already, so the settings leave it alone, and it goes through the filters of its own song and the
    /// effects of its groups and its Master. Nothing of use is left in it. Only its own volume and the limiter change
    /// `click`, and it shows on no track and goes to no effect. A caller that limits the result also measures its left
    /// and right level.
    Levels mix(const MixSettings& settings,
        const TrackBlocks& tracks,
        const TrackBlocks& earlier,
        StereoBlock out,
        const MetronomeClick& click = {});

    /// What each track is multiplied by now, with the volume of its group and the master volume.
    std::array<float, trackCount> faders() const;

    /// Another song is opened. The next mix starts with its settings instead of moving there, and the effects end.
    void leaveSong();

    /// The next mix starts with its settings in the same song. The effects ring on, and while they do, the volumes that
    /// come after them still move, because a jump would click.
    void startAfresh();

    /// See EffectRack.
    bool goesBySteps() const { return effects.goesBySteps() || groups.goesBySteps() || masterEffects.goesBySteps(); }

    /// Ends what still comes back from the effects with a short fade.
    void endEffects();

    /// Whether the effects have nothing left to play, also not after a gap.
    bool isSilent() const
    {
        return effects.isSilent() && groups.isSilent() && masterEffects.isSilent() && ends.isEmpty();
    }

    /// The same, and whatever comes next is mixed as after a long silence.
    bool isAtRest() const
    {
        return effects.isAtRest() && groups.isAtRest() && masterEffects.isAtRest() && ends.isEmpty()
            && clickDelay.isSilent();
    }

    /// A fader or a send that has moved takes 20 ms, or 5 ms when it has to be quick.
    int framesOfQuickMoves() const { return quickFrames; }

    /// How many samples late everything comes out with these effects, also the click. The limiter looks ahead, and so
    /// does each Maximizer. Of the groups, the latest one counts, because the others wait for it.
    int delayFrames(const HeardRack& rack, const HeardGroups& ofGroups, HeardChain ofMaster) const
    {
        return delayOfEffects(effects.framesLateOf(rack), ofGroups, ofMaster) + limiterDelayFrames();
    }
    int limiterDelayFrames() const { return limiter ? limiter->delayFrames() : 0; }
    /// Without the limiter.
    static int mostDelayFrames(double sampleRate)
    {
        return EffectRack::mostDelayFrames(sampleRate) + GroupEffects::mostDelayFrames(sampleRate)
            + EffectChain::mostDelayFrames(sampleRate, Rack::master);
    }

private:
    int delayOfEffects(int rackDelay, const HeardGroups& ofGroups, HeardChain ofMaster) const
    {
        return rackDelay + groups.delayFrames(ofGroups) + masterEffects.delayFrames(ofMaster);
    }
    /// How the effects end, for Master and for each group. All of it is empty now.
    struct Ends {
        StereoBlock master;
        GroupBlocks groups;
    };

    GroupEffects::Gains volumesOfGroups() const;
    std::array<float, rowCount> levelsOfGroups(const TrackBlocks& tracks, const TrackBlocks& earlier);
    TrackBlocks copyOf(const TrackBlocks& tracks);
    Ends roomForEnds();
    void addClick(StereoBlock out, std::span<const float> samples);

    int gainFrames;
    int quickFrames;
    bool isFirstMix = true;
    std::array<bool, rowCount> groupsJump{true, true, true, true}; ///< In the first mix.
    bool masterJumps = true; ///< The same.
    std::array<SmoothGain, trackCount> gains;
    std::array<SmoothGain, rowCount> groupGains;
    RecentLevels levelsOfTracks; ///< Before their faders.
    EffectRack effects;
    GroupEffects groups;
    TrackBuffers beforeGroups; ///< The tracks before the volumes of the groups.
    EffectChain masterEffects;
    std::vector<float> ending; ///< Room for all Ends.
    Leftovers ends;            ///< Of the effects, with the master volume that they had.
    SmoothGain masterGain;
    SmoothGain clickGain;
    ExtraDelay clickDelay;     ///< The click goes past all effects, but comes as late as the song.
    std::vector<float> clicks; ///< Room for them, first the left side and then the right one.
    std::optional<Limiter> limiter; ///< Empty for Limiting::byCaller.
};

} // namespace iconsequence
