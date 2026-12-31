#pragma once

#include "core/model/Eq.h"
#include "core/model/Racks.h"
#include "synth/mix/LufsMeter.h"
#include "synth/mix/StereoBlock.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace iconsequence {

/// How many decibels a compressor, a pumper or a maximizer takes away. The Gain of the first and the Loudness of the
/// last do not count.
struct Squash {
    float most = 0; ///< While a block went through.
    float last = 0; ///< At its end.
};

/// The same for each place, as they count in Racks.h. Never below 0, and 0 where neither is at work.
using SquashOfPlaces = std::array<float, allEffectPlaceCount>;

/// For the same places, how loud the reverb or the amp there is by itself, after its Volume and before the volume of
/// Master. In the rack each track has an amp of its own, and the loudest one counts. 1 is 0 dB, as for the meters: of
/// the tracks in the rack, and otherwise of Master or of four tracks. 0 where none is at work.
using LoudnessOfPlaces = std::array<float, allEffectPlaceCount>;

/// For the same places, how loud the sound is that goes into the effect there. Where tracks go through, it is the
/// loudest of them, each with its amount. 1 is 0 dB, as above. 0 for an effect without a picture of it.
using LoudnessIntoPlaces = std::array<float, allEffectPlaceCount>;

/// How far a gate is open, from 0 for shut to 1. It is the share of the sound that its door lets through. When several
/// tracks go through, the one that is open furthest counts.
struct Opening {
    float most = 0; ///< While a block went through.
    float last = 0; ///< At its end.
};

/// The same for each place, as they count in Racks.h. 0 where no gate is at work.
using OpeningOfPlaces = std::array<float, allEffectPlaceCount>;

/// For the same places, where the cutoff of a filter stands, in hertz and with all that moves it. 0 where no filter is
/// at work.
using CutoffOfPlaces = std::array<float, allEffectPlaceCount>;

/// Left flanger sweep at the end of the block, from -1 to 1 at full depth.
using FlangerSweeps = std::array<float, allEffectPlaceCount>;

/// One number for each place of an effect that changes all the time. It is for a picture, so the sound thread writes on
/// without a look at who reads.
class WatchedPlaces {
public:
    /// Whether they are on screen from now on. All begin at 0. Screen's thread.
    void watch(bool areOnScreen);
    /// While they are not, all this costs the sound thread one look at one number in each block. Any thread.
    bool areWatched() const { return onScreen.load(std::memory_order_relaxed); }

    /// The most in each place since the last call. When no new sound was worked out since then, the last one still
    /// counts, because what is heard goes on. Screen's thread.
    std::array<float, allEffectPlaceCount> take();
    /// What it was in each place at the end of the last block. Screen's thread.
    std::array<float, allEffectPlaceCount> look() const;

    /// The most in one place while a block was worked out, and what it was at the end. Sound thread, like clear().
    void show(std::size_t place, float mostOfBlock, float lastOfBlock);
    void clear();

private:
    struct Place {
        std::atomic<float> most{0}; ///< Since take().
        std::atomic<float> last{0};
    };

    std::array<Place, allEffectPlaceCount> places;
    std::atomic<bool> onScreen{false};
};

/// For the same places, how loud each side of the sound is that goes into the delay there: what the tracks send to it,
/// or all the sound of the four tracks or of Master. 1 is 0 dB, as above. 0 for every other effect.
struct LoudnessIntoDelays {
    std::array<float, allEffectPlaceCount> left{};
    std::array<float, allEffectPlaceCount> right{};
    /// The share of the echoes that Duck takes away at this moment, from 0 to 1. The echoes heard now are that much
    /// quieter, not those of the sound that goes in now.
    std::array<float, allEffectPlaceCount> heldBack{};

    friend bool operator==(const LoudnessIntoDelays&, const LoudnessIntoDelays&) = default;
};

/// The same as WatchedPlaces, with several numbers for each place.
class WatchedDelays {
public:
    void watch(bool areOnScreen);
    bool areWatched() const { return left.areWatched(); }
    LoudnessIntoDelays take() { return {left.take(), right.take(), heldBack.take()}; }

    void show(std::size_t place, LoudnessOfSides loudestOfBlock, float heldBackNow);
    void clear();

private:
    WatchedPlaces left;
    WatchedPlaces right;
    WatchedPlaces heldBack;
};

/// How far each band of an EQ reacts to its Threshold, from 0 (resting at 0 dB) to 1 (at full Gain).
using EqBandReactions = std::array<float, Eq::bandCount>;

struct EqReaction {
    EqBandReactions most{}; ///< While a block went through.
    EqBandReactions last{}; ///< At its end.
};

/// The same for each place, as they count in Racks.h.
using EqReactionsOfPlaces = std::array<EqBandReactions, allEffectPlaceCount>;

/// The same as WatchedPlaces, with one reaction for each band of an EQ.
class WatchedEqs {
public:
    void watch(bool areOnScreen);
    bool areWatched() const { return bands.front().areWatched(); }
    EqReactionsOfPlaces take();

    void show(std::size_t place, const EqReaction& reaction);
    void clear();

private:
    std::array<WatchedPlaces, Eq::bandCount> bands;
};

/// Short-term (3 s) LUFS of each effect place, as they count in Racks.h.
/// lufsSilent where no active Maximizer is at work or the sound is below -70 LUFS.
using LufsOfPlaces = std::array<float, allEffectPlaceCount>;

/// Lock-free atomic short-term LUFS readout for every effect place.
class WatchedLufs {
public:
    WatchedLufs();

    void watch(bool areOnScreen);
    bool areWatched() const { return onScreen.load(std::memory_order_relaxed); }
    LufsOfPlaces look() const;

    void show(std::size_t place, float lufs);
    void clear();

private:
    std::array<std::atomic<float>, allEffectPlaceCount> places;
    std::atomic<bool> onScreen{false};
};

struct BallPosition {
    enum class Leg : std::uint8_t { absent, rail, rebound, drain };
    Leg leg = Leg::absent;
    std::uint8_t destination = 0;
    std::uint16_t progress = 0;
    friend bool operator==(BallPosition, BallPosition) = default;
};

using BallPositions = std::array<BallPosition, 32>;
using BumperCounts = std::array<std::uint32_t, 3>;

struct PinballFrame {
    BallPositions balls{};
    BumperCounts hits{};
};

using BumperHitsOfPlaces = std::array<PinballFrame, allEffectPlaceCount>;

class WatchedBumperHits {
public:
    void watch(bool areOnScreen);
    bool areWatched() const { return onScreen.load(std::memory_order_relaxed); }
    BumperHitsOfPlaces look() const;

    void show(std::size_t place, const PinballFrame& frame);
    void clear();

private:
    struct Place {
        std::array<std::atomic<BallPosition>, BallPositions{}.size()> balls{};
        std::array<std::atomic<std::uint32_t>, BumperCounts{}.size()> hits{};
    };
    std::array<Place, allEffectPlaceCount> places{};
    std::atomic<bool> onScreen{false};
};

/// Active step index (0..15) of each Tremolo in Steps mode, or tremoloStepInactive when off, stopped, or unwatched.
inline constexpr std::int32_t tremoloStepInactive = -1;
using TremoloStepsOfPlaces = std::array<std::int32_t, allEffectPlaceCount>;

/// Lock-free atomic step-playhead mirror for Tremolo pedals and large views.
class WatchedTremoloSteps {
public:
    WatchedTremoloSteps();

    void watch(bool areOnScreen);
    bool areWatched() const { return onScreen.load(std::memory_order_relaxed); }
    TremoloStepsOfPlaces look() const;

    void show(std::size_t place, std::int32_t step);
    void clear();

private:
    std::array<std::atomic<std::int32_t>, allEffectPlaceCount> places;
    std::atomic<bool> onScreen{false};
};

} // namespace iconsequence
