#pragma once

#include "core/model/Racks.h"
#include "core/playback/PlaceInPattern.h"
#include "synth/mix/DelayEffect.h"
#include "synth/mix/EffectRack.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/MaximizerPlace.h"
#include "synth/mix/ReverbEffect.h"
#include "synth/mix/Sidechains.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"
#include "synth/voices/Leftovers.h"

#include <atomic>
#include <cstddef>
#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace iconsequence {

/// What the pictures of effects want to know. Null for each that nobody looks at.
struct EffectsOnScreen {
    WatchedSounds* sounds = nullptr;
    WatchedPlaces* compressors = nullptr;
    WatchedCompressor* compressor = nullptr;
    WatchedPlaces* reverbs = nullptr; ///< And amps.
    WatchedPlaces* gates = nullptr;
    WatchedPlaces* loudnessIn = nullptr;
    WatchedDelays* delays = nullptr;
    WatchedSends* sends = nullptr;
    WatchedRounds* rounds = nullptr; ///< Also while nobody looks, see roundToShow().
    WatchedEqs* eqs = nullptr;
};

/// The sound of the effects of Master or of four tracks. One whole sound goes through all of them, from the first to
/// the last. A delay and a reverb add to it, and leave it as it is otherwise. A Maximizer brings it later. Safe on the
/// sound thread, apart from the constructor and makeRoomFor().
class EffectChain {
public:
    /// No block may be longer than `mostFrames`. `zeroDecibels` is the level that a person sees as 0 dB in this sound.
    /// `rack` says how many places these are, and which ones on the screen.
    EffectChain(double sampleRateToUse, int mostFrames, float zeroDecibelsToUse, Rack rack = Rack::master);

    /// Allocates the memory for each delay and reverb that has none in its place yet. A place without it lets the sound
    /// go past. Call it for each song before the sound thread gets it, from one thread at a time. The sound thread may
    /// go on meanwhile.
    void makeRoomFor(std::span<const Effect> effects);

    /// How many samples late the sound comes out with these effects.
    int delayFrames(HeardChain wanted) const;
    static int mostDelayFrames(double sampleRate, Rack rack);

    /// Changes `sound` where it is. `stepFrames` is the length of a step now, also while the song is stopped. `place`
    /// is for the pumpers and tremolos, as in EffectRack::filter(), and `sidechains` for the compressors and the
    /// pumpers, as they are for the sound that comes in. Behind an effect that brings it later, they wait as long.
    void letThrough(StereoBlock sound,
        HeardChain wanted,
        double stepFrames,
        const std::optional<PlaceInPattern>& place = std::nullopt,
        const EffectsOnScreen& onScreen = {},
        const Sidechains& sidechains = {});

    /// The same for what still sounds of the song before, with the effects of that song. It makes no new echoes.
    void letThroughOfSongBefore(StereoBlock sound);

    /// Ends the echoes with a short fade. `last` is shortFadeFrames() long. It is how the sound ends that has gone in
    /// so far, and it becomes the end of what comes out. `isAnything` says whether there is a sound in it, and the
    /// answer says the same for what comes out. Everything else goes on.
    bool end(StereoBlock last, bool isAnything);

    /// The same, because another song is opened. The next block starts with its settings instead of moving there. From
    /// now on, the sound of the song before is as much quieter as `gain` says.
    bool leaveSong(StereoBlock last, bool isAnything, float gain);

    /// The next block has its settings at once, because the song starts again. As for EffectRack::startAfresh(),
    /// nothing jumps that something rings into. `ringsBefore` says whether the sound that goes in still rings.
    void startAfresh(bool ringsBefore);

    /// The sound has not gone through here for some time, and does from now on. `isInMidSound` says whether it goes on
    /// from there. Then a Maximizer comes as smoothly as if all of it had gone through here. The others always do.
    void beginAgain(bool isInMidSound);

    /// See EffectRack::goesBySteps().
    bool goesBySteps() const;

    /// Whether anything can still come without new sound.
    bool isRinging() const;
    bool isSilent() const;
    /// The same, and nothing here goes on after the last sound. See EffectRack::isAtRest().
    bool isAtRest() const;

private:
    /// Something that needs much memory, and that most songs never use.
    template <typename Sound>
    class WhenNeeded {
    public:
        void make(double rate)
        {
            if (made)
                return;
            made = std::make_unique<Sound>(rate);
            ready.store(made.get(), std::memory_order_release);
        }
        /// Null until it is made.
        Sound* get() const { return ready.load(std::memory_order_acquire); }
        bool isSilent() const
        {
            const Sound* sound = get();
            return sound == nullptr || sound->isSilent();
        }
        bool isAtRest() const
        {
            const Sound* sound = get();
            return sound == nullptr || sound->isAtRest();
        }
        bool needsPlayed() const
        {
            const Sound* sound = get();
            return sound != nullptr && sound->needsPlayed();
        }
        void clear()
        {
            if (Sound* sound = get())
                sound->clear();
        }

    private:
        std::unique_ptr<Sound> made; ///< Not for the sound thread.
        std::atomic<Sound*> ready{nullptr};
    };

    struct Place {
        Place(double rate, float levelOfZero, int longestEnd)
            : passage(rate, levelOfZero)
            , passageOfSongBefore(rate, levelOfZero)
            , maximizer(rate, longestEnd)
            , maximizerOfSongBefore(rate, longestEnd)
        {
            leftovers.prepare(longestEnd);
            endsGoingIn.prepare(longestEnd);
            endsGoingInOfSongBefore.prepare(longestEnd);
        }

        bool isClosed() const { return entrance.isStill() && entrance.now() == 0; }
        bool hasEchoes() const { return !delay.isSilent() || !reverb.isSilent(); }
        bool needsPlayed() const { return delay.needsPlayed() || reverb.needsPlayed(); }
        void clearEchoes()
        {
            delay.clear();
            reverb.clear();
        }
        bool isRinging() const
        {
            return !endsGoingIn.isEmpty() || !passage.isSilent() || hasEchoes() || !leftovers.isEmpty()
                || !maximizer.isSilent();
        }
        bool isRingingOfSongBefore() const
        {
            return !endsGoingInOfSongBefore.isEmpty() || !passageOfSongBefore.isSilent()
                || !maximizerOfSongBefore.isSilent();
        }
        /// Something that needs the whole sound gets an end together with what comes next. False when nothing does.
        bool takeEnd(StereoBlock last);

        Leftovers endsGoingIn; ///< See takeEnd().
        Leftovers endsGoingInOfSongBefore;
        EffectRack::Passage passage;
        EffectRack::Passage passageOfSongBefore;
        std::size_t kind = 0; ///< Of its HeardEffect, by HeardEffect::index().
        // No more than one of them sounds, because another kind of effect ends the one before.
        WhenNeeded<DelayEffect> delay;
        WhenNeeded<ReverbEffect> reverb;
        SmoothGain entrance; ///< Of what goes into them. As in EffectRack.
        Leftovers leftovers; ///< Of echoes that another kind of effect has ended.
        MaximizerPlace maximizer; ///< After everything else.
        MaximizerPlace maximizerOfSongBefore;
    };

    int framesLateAfter(const HeardEffect& effect) const;
    bool isAnyDucking(HeardChain wanted) const;
    void follow(Place& place, const HeardEffect& wanted);
    /// `shown` is for how much a compressor or a pumper takes away, and `shownDoors` for how far a gate is open.
    /// `loudestOfAmp` is as in AmpEffect, and `shownRound` as in PumperEffect.
    void letThroughPassage(Place& place,
        std::size_t onScreenNumber,
        StereoBlock sound,
        const std::optional<PlaceInPattern>& songPlace,
        const EffectsOnScreen& onScreen,
        Squash* shown,
        Opening* shownDoors,
        float* loudestOfAmp,
        WatchedRound* shownRound,
        const Sidechains& sidechains,
        EqReaction* shownEq);
    /// `playedHere` is for Duck::next(). `loudestOfReverb` rises to its loudest sample, if there is one, and
    /// `intoDelay` gets how loud the sound is that goes into a delay.
    void addEchoes(Place& place,
        std::size_t onScreenNumber,
        const HeardEffect& wanted,
        StereoBlock sound,
        std::span<const float> playedHere,
        double stepFrames,
        WatchedSends* watched,
        float* loudestOfReverb,
        LoudnessOfSides* intoDelay);
    StereoBlock goingInto(Place& place, StereoBlock sound);
    void endEchoes(Place& place);

    double sampleRate;
    float zeroDecibels;
    std::size_t firstOnScreen; ///< The number of its first place, as in Racks.h.
    int fadeFrames;
    bool isFirstBlock = true;
    bool startsAfresh = false;
    bool soundRingsBefore = false; ///< Only counts together with startsAfresh.
    std::deque<Place> places;      ///< As many as the rack has. None ever moves to other memory.
    std::vector<float> incoming;   ///< Room for one place, first the left side and then the right one.
    std::vector<float> played;     ///< How loud each frame of the sound is, before any echoes that are made in here.
    std::vector<float> ending;
    std::vector<float> silence;
};

} // namespace iconsequence
