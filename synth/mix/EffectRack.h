#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/AmpEffect.h"
#include "synth/mix/ChorusEffect.h"
#include "synth/mix/CompressorEffect.h"
#include "synth/mix/CrusherEffect.h"
#include "synth/mix/DelayEffect.h"
#include "synth/mix/DistortionEffect.h"
#include "synth/mix/EchoesOnInsert.h"
#include "synth/mix/EffectWays.h"
#include "synth/mix/EffectsOnScreen.h"
#include "synth/mix/EqEffect.h"
#include "synth/mix/ExtraDelay.h"
#include "synth/mix/FilterEffect.h"
#include "synth/mix/FlangerEffect.h"
#include "synth/mix/FuzzEffect.h"
#include "synth/mix/GateEffect.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/PumperEffect.h"
#include "synth/mix/RecentSound.h"
#include "synth/mix/ReverbEffect.h"
#include "synth/mix/RingModEffect.h"
#include "synth/mix/Sidechains.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/TinySpeakerEffect.h"
#include "synth/mix/StutterEffect.h"
#include "synth/mix/TremoloEffect.h"
#include "synth/mix/TubeDriveEffect.h"
#include "synth/mix/VinylEffect.h"
#include "synth/mix/WhenNeeded.h"

#include <array>
#include <cstddef>
#include <deque>
#include <optional>
#include <span>
#include <vector>

namespace iconsequence {

struct PassagePeaks {
    float* amp = nullptr;
    float* speaker = nullptr;
};

inline bool showsOutputPeak(const HeardEffect& effect)
{
    return std::holds_alternative<HeardAmp>(effect) || std::holds_alternative<HeardTinySpeaker>(effect);
}

inline PassagePeaks outputPeakOf(const HeardEffect& effect, float& peak)
{
    if (!isSwitchedOn(effect))
        return {};
    if (std::holds_alternative<HeardAmp>(effect))
        return {.amp = &peak};
    if (std::holds_alternative<HeardTinySpeaker>(effect))
        return {.speaker = &peak};
    return {};
}

/// For one sound that goes through a place as the first track. Nothing goes through on any other one, so those have no
/// samples.
TrackBlocks onFirstTrack(StereoBlock sound);
std::array<HeardValue, trackCount> allOfFirstTrack();
std::array<HeardValue, trackCount> firstTrackAmount(HeardValue amount);

/// The four tracks of each group, for what goes to them.
struct GroupsInMix {
    GroupBlocks into{};   ///< Where it is added to them, before their effects and their volume.
    TrackBlocks tracks{}; ///< As they are before the volume of their group.
};

/// The rack of effects that all tracks share. Each place gets a share of every track. Through an effect on Insert, the
/// tracks go themselves. One on Send gets copies of them, and only what it makes of those comes back. Safe on the sound
/// thread, apart from the constructor and makeRoomFor().
class EffectRack {
public:
    /// Allocates the memory for every kind of effect in every place, except a delay and a reverb on Insert. No block may
    /// be longer than `mostFrames`.
    EffectRack(double sampleRateToUse, int mostFrames);

    /// Allocates memory for delays and reverbs on Insert, and for Distortion, Flanger and Tiny speaker.
    void makeRoomFor(const Song& song);

    /// Lets the tracks go through everything on Insert, one after the other. Comes before addTo(), so that the effects
    /// on Send get what is left. `earlier` is what each track still plays of the song before, and goes through the
    /// effects of that song. `place` is that of the first frame, for the pumpers and tremolos. No step may begin after
    /// that frame. It is empty while the song stands still. `stepFrames` is as for addTo(). `sidechains` is for the
    /// compressors, pumpers, gates and filters. A track that has gone through a tube drive, a fuzz or a crusher comes
    /// to them a few samples late, but not all tracks do, so nothing waits for that.
    void filter(const TrackBlocks& tracks,
        const TrackBlocks& earlier,
        const HeardRack& wanted,
        const std::optional<PlaceInPattern>& place,
        double stepFrames,
        const EffectsOnScreen& onScreen = {},
        const Sidechains& sidechains = {});

    /// Adds what comes back from everything on Send. What goes into another place first goes through that one. A delay
    /// and a reverb add their own sound to it, and all others change it. `heard` is each track after its volume, MUTE
    /// and SOLO, and after the volume of its group. What comes back to its own group takes it from `groups` instead, or
    /// that volume would count twice. `stepFrames` is the length of a step now, also while the song is stopped.
    /// `groups` may be empty as long as goesToGroups() has never said yes since the song has started. The last two are
    /// as for filter().
    void addTo(StereoBlock out,
        const TrackBlocks& heard,
        const HeardRack& wanted,
        double stepFrames,
        const EffectsOnScreen& onScreen = {},
        const GroupsInMix& groups = {},
        const std::optional<PlaceInPattern>& place = std::nullopt,
        const Sidechains& sidechains = {});

    static int mostDelayFrames(double sampleRate);
    /// How many samples late everything comes back from addTo(). A tube drive, a fuzz, a crusher and a through-zero
    /// flanger bring their sound later. Together with the tracks as they are, it would lose some of its highs, so those
    /// have to wait as long.
    static int framesLate(const HeardRack& wanted, double sampleRate = 48000);
    int framesLateOf(const HeardRack& wanted) const { return framesLate(wanted, sampleRate); }

    /// Whether anything goes to four tracks with these goals, or is still on its way there.
    bool goesToGroups(const EffectGoals& goals) const;
    /// Whether anything still comes to these four tracks without new sound.
    bool ringsIntoGroup(std::size_t group) const { return ways.ringsIntoGroup(group, silentPlaces()); }

    /// Ends what still sounds in here with a short fade, and adds that end to `last`, or to `lastOfGroups` where it
    /// goes to four tracks. Each is shortFadeFrames() long. False when there is none. What begins now sounds the same
    /// each time, also in an export.
    bool end(StereoBlock last, const GroupBlocks& lastOfGroups = {});

    /// The same, because another song is opened. The next block starts with its settings instead of moving there. The
    /// tracks of the song before are quieter from now on by `masterGain` and by `groupGains`, which is what they were
    /// multiplied by after filter().
    bool leaveSong(StereoBlock last,
        float masterGain,
        const std::array<float, rowCount>& groupGains = {1, 1, 1, 1},
        const GroupBlocks& lastOfGroups = {});

    /// The next block has its sends and amounts at once, because the song starts again and no track sounds. The
    /// compressors begin anew with it, and the gates shut. What rings goes on, and no amount jumps in what it goes
    /// through, or that would click.
    void startAfresh();

    /// Whether a pumper or a tremolo has tracks, also one that is on its way out. They need each step to begin with a
    /// block.
    bool goesBySteps() const;

    /// Whether anything can still come from filter() without new sound.
    bool isRingingInTracks() const;
    /// The same, or from addTo().
    bool isRinging() const;
    bool isSilent() const;
    /// The same, and each compressor and pumper has let go completely, each gate is shut, and the next sound begins a
    /// new wave of each tremolo. That can take longer than the last sound.
    bool isAtRest() const;

    /// What the tracks go through in one place. When another kind of effect comes there, they still take a moment to
    /// leave the one before. An EffectChain has the same, for one sound instead of the tracks.
    struct Passage {
        explicit Passage(double sampleRate)
            : filter(sampleRate)
            , eq(sampleRate)
            , compressor(sampleRate)
            , tubeDrive(sampleRate)
            , pumper(sampleRate)
            , gate(sampleRate)
            , tremolo(sampleRate)
            , amp(sampleRate)
            , fuzz(sampleRate)
            , crusher(sampleRate)
            , levelOfZero(fullLevel)
        {
        }
        /// `zeroDecibels` is the level that a person sees as 0 dB. For tracks, it is fullLevel.
        Passage(double sampleRate, float zeroDecibels)
            : filter(sampleRate, zeroDecibels)
            , eq(sampleRate, zeroDecibels)
            , compressor(sampleRate, zeroDecibels)
            , tubeDrive(sampleRate, zeroDecibels)
            , pumper(sampleRate)
            , gate(sampleRate, zeroDecibels)
            , tremolo(sampleRate)
            , amp(sampleRate, zeroDecibels)
            , fuzz(sampleRate, zeroDecibels)
            , crusher(sampleRate, zeroDecibels)
            , levelOfZero(zeroDecibels)
        {
        }
        /// Shallow copy for EffectChain::end() when needsWholeSound() is false; does not allocate WhenNeeded effects.
        Passage(const Passage& other)
            : filter(other.filter)
            , eq(other.eq)
            , compressor(other.compressor)
            , tubeDrive(other.tubeDrive)
            , pumper(other.pumper)
            , gate(other.gate)
            , tremolo(other.tremolo)
            , amp(other.amp)
            , fuzz(other.fuzz)
            , crusher(other.crusher)
            , levelOfZero(other.levelOfZero)
        {
        }
        Passage& operator=(const Passage&) = delete;

        /// Allocates DistortionEffect off the sound thread. Safe while the sound thread runs.
        void makeDistortion(double rate) { distortion.make(rate, levelOfZero, true); }
        void makeFlanger(double rate, bool singleTrack) { flanger.make(rate, levelOfZero, singleTrack, true); }
        void makeSpeaker(double rate) { speaker.make(rate, levelOfZero); }
        void makeVinyl(double rate, int tracks) { vinyl.make(rate, levelOfZero, tracks); }
        void arrivePreparedEffects()
        {
            if (auto* record = vinyl.get())
                record->arrive();
            if (DistortionEffect* dist = distortion.get())
                dist->arrive();
            if (auto* pedal = speaker.get())
                pedal->arrive();
        }
        void arriveFlanger()
        {
            if (FlangerEffect* effect = flanger.get())
                effect->arrive();
        }
        /// Allocates RingModEffect off the sound thread. Safe while the sound thread runs.
        void makeRingMod(double rate) { ringMod.make(rate, true); }
        void arriveRingMod()
        {
            if (RingModEffect* rm = ringMod.get())
                rm->arrive();
        }
        /// Allocates ChorusEffect off the sound thread. Safe while the sound thread runs.
        void makeChorus(double rate, std::size_t maxTracks = trackCount)
        {
            chorus.make(rate, levelOfZero, maxTracks, true);
        }
        void arriveChorus()
        {
            if (ChorusEffect* ch = chorus.get())
                ch->arrive();
        }
        /// Moves current ringing state into `before` (scaled by `gain` and `groupGains`) and resets this passage in
        /// place without allocating on the sound thread.
        void transferTo(Passage& before,
            double rate,
            float gain,
            const std::array<float, rowCount>& groupGains = {1, 1, 1, 1});
        void resetInPlace(double rate);

        void follow(
            const HeardEffect& wanted, const std::array<HeardValue, trackCount>& amounts, double stepFrames);
        /// Whatever holds no sound stands where it goes at once, unless something rings into it. `isQuiet` says whether
        /// nothing rings in the places before, and the answer says the same for the next place.
        bool arriveInSilence(bool isQuiet);
        /// The peaks measure only the part that goes through the pedal.
        void letThrough(const TrackBlocks& tracks,
            const std::optional<PlaceInPattern>& place,
            SoundToScreen soundToScreen = {},
            Squash* shown = nullptr,
            WatchedCompressor* watchedCompressor = nullptr,
            Opening* shownDoors = nullptr,
            PassagePeaks peaks = {},
            WatchedRound* shownRound = nullptr,
            const Sidechains& sidechains = {},
            EqReaction* shownEq = nullptr);
        void turnDown(float gain, const std::array<float, rowCount>& groupGains = {1, 1, 1, 1});
        /// Nothing of what has gone through rings on. A compressor goes on squashing as it does.
        void forgetSound();
        void beginSteps()
        {
            eq.beginSteps();
            if (auto* repeat = stutter.get())
                repeat->end();
        }
        /// Whether it bends what goes through, or goes by how loud all of that is. Two sounds that go through one by
        /// one then do not add up to what both together would give.
        bool needsWholeSound() const
        {
            return !stutter.isSilent() || tubeDrive.isAnyUsed() || gate.isAnyUsed() || amp.isAnyUsed() || fuzz.isAnyUsed()
                || crusher.isAnyUsed() || (distortion.get() != nullptr && distortion.get()->isAnyUsed())
                || (speaker.get() != nullptr && speaker.get()->isAnyUsed())
                || (ringMod.get() != nullptr && ringMod.get()->isAnyUsed())
                || (vinyl.get() != nullptr && vinyl.get()->isAnyUsed())
                || (chorus.get() != nullptr && chorus.get()->isAnyUsed())
                || (flanger.get() != nullptr && flanger.get()->isAnyUsed());
        }
        /// See EffectRack::goesBySteps().
        bool goesBySteps() const
        {
            return pumper.hasTracks() || tremolo.hasTracks() || filter.goesByPlace()
                || (distortion.get() != nullptr && distortion.get()->goesByPlace())
                || (ringMod.get() != nullptr && ringMod.get()->goesByPlace())
                || (chorus.get() != nullptr && chorus.get()->goesByPlace())
                || (flanger.get() != nullptr && flanger.get()->goesByPlace());
        }
        /// The other ones hold no sound.
        bool isSilent() const
        {
            return filter.isSilent() && eq.isSilent() && tubeDrive.isSilent() && pumper.isSilent() && amp.isSilent()
                && fuzz.isSilent() && crusher.isSilent() && distortion.isSilent() && ringMod.isSilent()
                && chorus.isSilent() && speaker.isSilent() && stutter.isSilent() && flanger.isSilent()
                && vinyl.isSilent();
        }
        bool isAtRest() const
        {
            return isSilent() && filter.isAtRest() && eq.isAtRest() && compressor.isAtRest() && pumper.isAtRest()
                && gate.isAtRest() && tremolo.isAtRest()
                && (distortion.get() == nullptr || distortion.get()->isAtRest())
                && (ringMod.get() == nullptr || ringMod.get()->isAtRest())
                && chorus.isAtRest() && vinyl.isAtRest()
                && (flanger.get() == nullptr || flanger.get()->isAtRest());
        }

        FilterEffect filter;
        EqEffect eq;
        CompressorEffect compressor;
        TubeDriveEffect tubeDrive;
        PumperEffect pumper;
        GateEffect gate;
        TremoloEffect tremolo;
        AmpEffect amp;
        FuzzEffect fuzz;
        CrusherEffect crusher;
        float levelOfZero;
        WhenNeeded<StutterEffect> stutter;
        WhenNeeded<VinylEffect> vinyl;
        WhenNeeded<DistortionEffect> distortion;
        WhenNeeded<RingModEffect> ringMod;
        WhenNeeded<ChorusEffect> chorus;
        WhenNeeded<TinySpeakerEffect> speaker;
        WhenNeeded<FlangerEffect> flanger;
    };

private:
    /// For an effect on Send that changes what goes through it. The copies of all tracks and what comes from other
    /// effects are one sound here, and that goes through its passage as the first track.
    struct CopiesOfTracks {
        explicit CopiesOfTracks(double rate);

        /// Nothing of what has gone through is left.
        void beginAnew(double rate);
        bool isSilent() const { return passage.isSilent() && !waitingToGoIn.hasMore() && !waitingToGoOn.hasMore(); }
        bool isAtRest() const { return passage.isAtRest() && waitingToGoIn.isSilent() && waitingToGoOn.isSilent(); }

        Passage passage;
        ExtraDelay waitingToGoIn; ///< The copies, for other effects that come late.
        ExtraDelay waitingToGoOn; ///< All of it, for the latest one of those that it comes together with.
        RecentSound recent;       ///< Of what has gone on, for its end.
    };

    struct Place {
        explicit Place(double sampleRate)
            : delay(sampleRate)
            , reverb(sampleRate)
            , passage(sampleRate)
            , passageOfSongBefore(sampleRate)
            , copies(sampleRate)
        {
        }

        /// `playedHere` is for Duck::next(). `loudestOfReverb` rises to its loudest sample, if there is one.
        void addTo(StereoBlock out,
            StereoBlock in,
            std::span<const float> playedHere,
            double stepFrames,
            float* loudestOfReverb);
        /// Whether a Duck listens, also while nothing goes in and nothing sounds.
        bool needsPlayed() const;
        /// Goes on without any new sound for as long as `out` is, and then ends.
        void addLastTo(StereoBlock out, StereoBlock nothing);
        bool isSilent() const { return delay.isSilent() && reverb.isSilent() && copies.isSilent(); }
        /// The same, and nothing has just come out of it either. Copies go through most effects without any delay.
        bool isQuiet() const { return isSilent() && copies.recent.isSilent(); }

        std::array<SmoothGain, trackCount> sends;
        /// The same for GroupsInMix::tracks. Each track has only one of the two, apart from the way to the other one.
        std::array<SmoothGain, trackCount> sendsToOwnGroup;
        /// For all that comes in. It is closed while the effect is off, so what the effect still holds rings out. After
        /// an end, what sounds at that moment must not come in with a jump.
        SmoothGain entrance;
        bool isClosed() const { return entrance.isStill() && entrance.now() == 0; }
        /// For what comes from other effects, also while this one is off. It only begins at 0 where that went through
        /// the effect before in this place, because the end of that has all of it.
        SmoothGain entranceOfOthers;

        HeardEffect effect;
        bool changesCopies = false; ///< See changesCopies() in HeardEffects.h.
        // No more than one of them sounds, because another kind of effect ends the one before.
        DelayEffect delay;
        ReverbEffect reverb;
        Passage passage;
        Passage passageOfSongBefore;
        CopiesOfTracks copies;
    };

    void follow(std::size_t number, const HeardRack& wanted, double stepFrames);
    void followCopies(std::size_t number, const HeardRack& wanted, double stepFrames, bool isNew, bool isUnheard);
    void followSends(Place& place, std::size_t number, const HeardRack& wanted);
    int followGoals(const HeardRack& wanted);
    EffectWays::Places silentPlaces() const;
    EffectWays::Places placesThatChangeCopies() const;
    void addPartTo(StereoBlock out,
        const TrackBlocks& heard,
        double stepFrames,
        const EffectsOnScreen& onScreen,
        const GroupsInMix& groups,
        const std::optional<PlaceInPattern>& songPlace,
        const Sidechains& sidechains);
    void addEchoesTo(StereoBlock out,
        std::size_t number,
        const TrackBlocks& heard,
        double stepFrames,
        const EffectsOnScreen& onScreen,
        const GroupsInMix& groups,
        std::span<float> playedHere);
    void letCopiesThrough(StereoBlock sound,
        std::size_t number,
        const TrackBlocks& heard,
        const EffectsOnScreen& onScreen,
        const GroupsInMix& groups,
        const std::optional<PlaceInPattern>& songPlace,
        const Sidechains& sidechains,
        std::span<float> playedHere);
    bool collect(Place& place,
        const TrackBlocks& heard,
        const TrackBlocks& beforeGroups,
        std::optional<StereoBlock> others,
        StereoBlock in,
        std::span<float> playedHere);
    std::span<float> playedInto(std::size_t place, int frames);
    void passPlayedOn(std::size_t from, int frames);
    void end(std::size_t number);

    double sampleRate;
    int fadeFrames;
    int moveFrames;
    bool isFirstBlock = true;
    bool startsAfresh = false;
    EffectWays::Places startInSilence{}; ///< Where nothing goes in. Only counts together with startsAfresh.
    std::deque<Place> places;
    std::vector<float> incoming; ///< For one place, first the left side and then the right one.
    std::vector<float> sent;     ///< The same, only from the tracks, for a Duck.
    std::vector<float> played;   ///< For the Duck of each place: how loud each frame is that somebody plays into it.
    std::vector<float> ending;
    std::vector<float> silence;
    EffectWays ways;
    EchoesOnInsert echoes;
};

} // namespace iconsequence
