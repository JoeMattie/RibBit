#pragma once

#include "core/model/Amp.h"
#include "core/model/Chorus.h"
#include "core/model/Crusher.h"
#include "core/model/Distortion.h"
#include "core/model/Eq.h"
#include "core/model/Flanger.h"
#include "core/model/Fuzz.h"
#include "core/model/Gate.h"
#include "core/model/Maximizer.h"
#include "core/model/Pumper.h"
#include "core/model/RingMod.h"
#include "core/model/Song.h"
#include "core/model/Tremolo.h"
#include "synth/mix/HeardValue.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>

namespace iconsequence {

// The effects as they are heard now. That is how the song has them, or how automation has changed them. What each
// setting means stands with the effect of the song.

struct HeardDelay {
    EchoSteps left;
    EchoSteps right;
    HeardValue repeats;
    HeardValue highCut;
    HeardValue volume;
    HeardValue duck;
    bool pingPong = false;
    HeardValue tape;
    bool isOn = true;

    friend bool operator==(const HeardDelay&, const HeardDelay&) = default;
};

struct HeardReverb {
    HeardValue length;
    bool gapSync = false;
    HeardValue gap;
    HeardValue gapSteps;
    HeardValue lowCut;
    HeardValue highCut;
    HeardValue volume;
    HeardValue duck;
    HeardValue shimmer;
    bool isOn = true;
    bool isFrozen = false;

    friend bool operator==(const HeardReverb&, const HeardReverb&) = default;
};

struct HeardFilter {
    TrackFilter::Type type = TrackFilter::Type::low;
    HeardValue cutoff;
    HeardValue resonance;
    HeardValue gain; ///< In decibels.
    TrackFilter::Slope slope = TrackFilter::Slope::of12;
    HeardValue wobble; ///< In percent.
    TrackFilter::Shape shape = TrackFilter::Shape::sine;
    bool sync = true;
    WobbleSteps steps = TrackFilter{}.steps;
    HeardValue speed; ///< In hertz, so no longer in hundredths.
    HeardValue follow; ///< In percent.
    Sidechain sidechain{0}; ///< As in TrackFilter.
    bool isOn = true;
    HeardValue mix{100};

    friend bool operator==(const HeardFilter&, const HeardFilter&) = default;
};

struct HeardEqBand {
    EqBand::Type type = EqBand::Type::bell;
    HeardValue frequency;
    HeardValue gain; ///< In decibels.
    HeardValue q;    ///< No longer in tenths.
    EqBand::Slope slope = EqBand::Slope::of12;
    HeardValue shift; ///< From -1 to 1.
    EqBand::Part part = EqBand::Part::stereo;
    HeardValue threshold{static_cast<float>(eqThresholdOff)}; ///< In decibels. Below EqThreshold::lowest is Off.

    friend bool operator==(const HeardEqBand&, const HeardEqBand&) = default;
};

/// A person listens to the part of the sound that one band of an EQ touches, before its Gain.
/// Only live: never in a song, Undo, automation notes or an export.
struct EqBandSolo {
    std::uint32_t effect = 0; ///< Identity::tag() of the EQ in Song::effectIdentities.
    std::size_t band = 0;     ///< Counts from 0, up to Eq::bandCount - 1.

    friend bool operator==(const EqBandSolo&, const EqBandSolo&) = default;
};

struct HeardEq {
    std::array<HeardEqBand, Eq::bandCount> bands;
    bool isOn = true;
    HeardValue mix{100};
    std::optional<std::uint8_t> soloBand{}; ///< Live only: hear only this band's part of the sound, before its Gain.

    friend bool operator==(const HeardEq&, const HeardEq&) = default;
};

struct HeardCompressor {
    HeardValue threshold; ///< In decibels. At 0, a sound on a track reaches fullLevel.
    HeardValue ratio;     ///< At 4, a quarter of the decibels over the threshold is left. At 1, all of them.
    HeardValue attack;    ///< In milliseconds. After this time, it has gone about two thirds of the way.
    HeardValue release;   ///< The same for the way back.
    HeardValue gain;      ///< In decibels.
    HeardValue mix{100};  ///< In percent.
    CompressorSidechain sidechain{0}; ///< As in Compressor.
    HeardValue bassCut{0};            ///< In hertz. 0 when it is off.
    bool autoGain = false;
    bool isOn = true;

    friend bool operator==(const HeardCompressor&, const HeardCompressor&) = default;
};

struct HeardTubeDrive {
    HeardValue drive;  ///< In percent, and the tone too.
    HeardValue tone;
    HeardValue cleanBass{0}; ///< In hertz. 0 is off.
    HeardValue volume; ///< In decibels.
    TubeDrive::Mode mode = TubeDrive::Mode::tube;
    bool isOn = true;
    HeardValue mix{100};

    friend bool operator==(const HeardTubeDrive&, const HeardTubeDrive&) = default;
};

struct HeardPumper {
    bool sync = true;
    PumperSteps steps = Pumper{}.steps;
    HeardValue speed; ///< In hertz, so no longer in tenths.
    HeardValue depth; ///< In percent, as all that follow.
    HeardValue attack;
    HeardValue hold;
    HeardValue release;
    HeardValue shape;
    HeardValue shift;
    Sidechain sidechain{0}; ///< As in Pumper.
    HeardValue bassOnly{0}; ///< In hertz. 0 is off.
    bool isOn = true;
    HeardValue mix{100};
    std::optional<PumperCurve> customCurve{};

    friend bool operator==(const HeardPumper&, const HeardPumper&) = default;
};

struct HeardAmp {
    HeardValue gain; ///< In percent, and the next three too.
    HeardValue bass;
    HeardValue mid;
    HeardValue treble;
    HeardValue volume;    ///< In decibels.
    HeardValue sweetSpot; ///< In hertz.
    Amp::Model model = Amp::Model::britishCrunch;
    bool isOn = true;
    HeardValue mix{100};
    Amp::Box box = Amp::Box::standard;
    Amp::Mic mic = Amp::Mic::nearCenter;

    friend bool operator==(const HeardAmp&, const HeardAmp&) = default;
};

struct HeardFuzz {
    HeardValue drive; ///< In percent, and the next two too.
    HeardValue fuzz;
    HeardValue tone;
    HeardValue volume; ///< In decibels.
    bool isOn = true;
    HeardValue mix{100};
    HeardValue octave{0}; ///< In percent, as Starve.
    HeardValue starve{0};

    friend bool operator==(const HeardFuzz&, const HeardFuzz&) = default;
};

struct HeardCrusher {
    HeardValue bits;   ///< It is rounded to whole ones.
    HeardValue rate;   ///< In hertz. The nearest of crusherHertz counts.
    HeardValue jitter; ///< In percent, as the next one.
    HeardValue tone;
    HeardValue cleanBass{0}; ///< In hertz. 0 is off.
    HeardValue volume; ///< In decibels.
    bool isOn = true;
    HeardValue mix{100};

    friend bool operator==(const HeardCrusher&, const HeardCrusher&) = default;
};

struct HeardDistortion {
    HeardValue gain;      ///< In percent, and the next three too.
    HeardValue bass;
    HeardValue treble;
    HeardValue scoop;     ///< From -100 to 100.
    HeardValue sweetSpot; ///< In hertz.
    HeardValue volume;    ///< In decibels.
    HeardValue magic;     ///< In percent. 0 is Piece 1 distortion alone.
    Distortion::Ball ball = Distortion::Ball::roll;
    bool sync = true;
    DistortionSteps steps = Distortion{}.steps;
    HeardValue speed;     ///< In hertz, no longer in tenths.
    bool isOn = true;
    HeardValue mix{100};

    friend bool operator==(const HeardDistortion&, const HeardDistortion&) = default;
};

struct HeardRingMod {
    HeardValue frequency; ///< In hertz.
    HeardValue transpose; ///< In semitones around the tracked pitch when Follow notes is on.
    HeardValue wave;      ///< In percent: 0 Sine, 33 Triangle, 67 Saw, 100 Square.
    RingMod::Direction direction = RingMod::Direction::both;
    HeardValue wobble;    ///< In percent.
    bool sync = false;
    RingModSteps steps = RingMod{}.steps;
    HeardValue speed;     ///< In hertz, no longer in hundredths.
    bool followNotes = false;
    HeardValue mix{50};   ///< In percent. Linked two-way with strip/Master row Mix.
    bool isOn = true;

    friend bool operator==(const HeardRingMod&, const HeardRingMod&) = default;
};

struct HeardChorus {
    bool sync = false;
    ChorusSteps steps = Chorus{}.steps;
    HeardValue speed;        ///< In hertz, no longer in hundredths.
    HeardValue depth;        ///< In percent.
    HeardValue voices;       ///< 1 to 8.
    HeardValue stereo;       ///< In percent.
    HeardValue cleanBass{0}; ///< In hertz. 0 is off.
    bool warm = false;
    HeardValue mix{50};      ///< In percent. 100 is pure wet vibrato.
    bool isOn = true;

    friend bool operator==(const HeardChorus&, const HeardChorus&) = default;
};

/// A person compares a Maximizer against its latency-matched dry input at matched loudness.
/// Only live: never in a song, Undo, automation notes or an export.
struct MaximizerCompare {
    std::uint32_t effect = 0; ///< Identity::tag() of the Maximizer in Song::effectIdentities.

    friend bool operator==(const MaximizerCompare&, const MaximizerCompare&) = default;
};

struct HeardMaximizer {
    HeardValue loudness; ///< In decibels, no longer in halves. The ceiling too.
    HeardValue ceiling;
    HeardValue release;  ///< In milliseconds.
    bool isOn = true;
    bool compare = false; ///< Live only: audition latency-matched dry input at matched loudness.

    friend bool operator==(const HeardMaximizer&, const HeardMaximizer&) = default;
};

struct HeardGate {
    HeardValue threshold; ///< In decibels. At 0, a sound reaches fullLevel.
    HeardValue attack;    ///< In milliseconds, as all that follow. For the whole way.
    HeardValue hold;
    HeardValue release;                    ///< For the whole way back.
    HeardValue range{GateRange::highest}; ///< In decibels. The highest is Full.
    Sidechain sidechain{0};               ///< As in Gate.
    bool isOn = true;
    HeardValue mix{100};

    friend bool operator==(const HeardGate&, const HeardGate&) = default;
};

struct HeardTremolo {
    bool sync = true;
    TremoloSteps steps = Tremolo{}.steps;
    HeardValue speed; ///< In hertz, so no longer in tenths.
    HeardValue depth; ///< In percent, as the next two.
    HeardValue shape;
    HeardValue stereo;
    bool isOn = true;
    HeardValue mix{100};
    bool useSteps = false;
    TremoloPatternLength patternLength = TremoloPatternLength::of16;
    TremoloStepLevels stepLevels = defaultTremoloStepLevels;

    friend bool operator==(const HeardTremolo&, const HeardTremolo&) = default;
};

struct HeardTinySpeaker {
    TinySpeaker::Speaker speaker = TinySpeaker::Speaker::pocketRadio;
    HeardValue size{50};
    HeardValue dirt{30};
    HeardValue battery{100};
    HeardValue noise{0};
    HeardValue volume{0};
    bool isOn = true;
    HeardValue mix{100};

    friend bool operator==(const HeardTinySpeaker&, const HeardTinySpeaker&) = default;
};

struct HeardStutter {
    bool isOn = true;
    HeardValue length;
    HeardValue every;
    HeardValue chance;
    HeardValue pitch;
    HeardValue fade;
    HeardValue slowDown;
    bool reverse = false;
    bool hold = false;
    bool chop = false;
    HeardValue mix;

    friend bool operator==(const HeardStutter&, const HeardStutter&) = default;
};

struct HeardFlanger {
    bool sync = false;
    FlangerSteps steps = Flanger{}.steps;
    HeardValue speed;    ///< In hertz, no longer in hundredths.
    HeardValue depth;    ///< In percent.
    HeardValue delay;    ///< In milliseconds, no longer in tenths.
    HeardValue feedback; ///< From -95 to +95 percent.
    HeardValue stereo;   ///< In percent.
    HeardValue mix{50};  ///< In percent.
    bool throughZero = false;
    bool isOn = true;

    friend bool operator==(const HeardFlanger&, const HeardFlanger&) = default;
};

struct HeardVinyl {
    HeardValue year;
    HeardValue wear;
    HeardValue crackle;
    HeardValue warp;
    HeardValue noise;
    HeardValue mix;
    bool stop = false;
    bool isOn = true;

    friend bool operator==(const HeardVinyl&, const HeardVinyl&) = default;
};

using HeardEffect = std::variant<NoEffect, HeardDelay, HeardReverb, HeardFilter, HeardEq, HeardCompressor,
    HeardTubeDrive, HeardPumper, HeardGate, HeardTremolo, HeardAmp, HeardFuzz, HeardCrusher, HeardDistortion,
    HeardRingMod, HeardChorus, HeardFlanger, HeardMaximizer, HeardTinySpeaker, HeardStutter, HeardVinyl>;

/// Not for an effect that is off, and not for an empty place.
inline bool isSwitchedOn(const HeardEffect& effect)
{
    return std::visit([]([[maybe_unused]] const auto& kind) { return kind.isOn; }, effect); // NoEffect needs no object.
}

/// Whether it is a gate that is switched on.
inline bool isGateOn(const HeardEffect& effect)
{
    return std::holds_alternative<HeardGate>(effect) && isSwitchedOn(effect);
}

/// Whether it plays what goes in again later, and leaves the sound itself as it is.
inline bool makesEchoes(const HeardEffect& effect)
{
    return std::holds_alternative<HeardDelay>(effect) || std::holds_alternative<HeardReverb>(effect);
}

/// Whether it works at a higher rate, which brings its sound HigherRate::framesLate later.
inline bool goesHigher(const HeardEffect& effect)
{
    return std::holds_alternative<HeardTubeDrive>(effect) || std::holds_alternative<HeardFuzz>(effect)
        || std::holds_alternative<HeardAmp>(effect) || std::holds_alternative<HeardDistortion>(effect);
}

/// The strip Mix is 100 for effects with their own Mix, Delay, Reverb, Maximizer and empty places.
inline HeardValue stripMixOf(const HeardEffect& effect)
{
    return std::visit(
        []<typename Kind>(const Kind& kind) -> HeardValue {
            if constexpr (requires { kind.mix; } && !std::is_same_v<Kind, HeardCompressor>
                          && !std::is_same_v<Kind, HeardRingMod>
                          && !std::is_same_v<Kind, HeardChorus>
                          && !std::is_same_v<Kind, HeardFlanger>)
                return withinRange<EffectMix>(kind.mix);
            else
                return HeardValue{100};
        },
        effect);
}

/// Whether it is a delay or a reverb that anything new is heard of: it is on, and its Volume is not 0.
bool addsSound(const HeardEffect& effect);

/// The Duck of a delay or a reverb. 0 for everything else.
HeardValue duckOf(const HeardEffect& effect);

/// Whether it turns down what goes through it, and has a picture of that.
inline bool squashes(const HeardEffect& effect)
{
    return std::holds_alternative<HeardCompressor>(effect) || std::holds_alternative<HeardPumper>(effect)
        || std::holds_alternative<HeardMaximizer>(effect);
}

/// Whether it is switched on and has a picture of how loud the sound is that goes into it.
inline bool showsLoudnessIn(const HeardEffect& effect)
{
    return (std::holds_alternative<HeardTubeDrive>(effect) || std::holds_alternative<HeardChorus>(effect)
            || std::holds_alternative<HeardFlanger>(effect) || std::holds_alternative<HeardRingMod>(effect)
            || std::holds_alternative<HeardVinyl>(effect) || std::holds_alternative<HeardCrusher>(effect))
        && isSwitchedOn(effect);
}

/// Everything that the rack goes by.
struct HeardRack {
    std::array<HeardEffect, effectPlaceCount> effects;
    std::array<std::array<HeardValue, effectPlaceCount>, trackCount> sends; ///< What each track sends to each place.
    EffectGoals goals{};
    EffectSwitches turnedAround{};            ///< As Song::effectsTurnedAround.
    std::array<bool, rowCount> mutedGroups{}; ///< Nothing comes to these four tracks. See TrackGroupSettings::mute.
    /// Those to an effect on Send, and MUTE of four tracks, take 5 ms instead of 20, to get there just before a step.
    bool sendsAreQuick = false;
};

/// Whether an effect here gets a copy of the tracks, and leaves them as they are.
inline bool isOnSend(const HeardRack& rack, std::size_t place)
{
    const HeardEffect& effect = rack.effects[place];
    return !std::holds_alternative<NoEffect>(effect) && makesEchoes(effect) != rack.turnedAround[place];
}

/// The same, and all of the copy goes through the effect, as the tracks would on Insert.
inline bool changesCopies(const HeardRack& rack, std::size_t place)
{
    return isOnSend(rack, place) && !makesEchoes(rack.effects[place]);
}

/// Whether each track that goes through this place gets echoes of its own there, and keeps them.
inline bool echoesOnInsert(const HeardRack& rack, std::size_t place)
{
    return makesEchoes(rack.effects[place]) && !isOnSend(rack, place);
}

/// Everything that an EffectChain goes by.
using HeardChain = std::span<const HeardEffect>;
using HeardMaster = std::array<HeardEffect, masterPlaceCount>;
using HeardGroup = std::array<HeardEffect, groupPlaceCount>;

/// Everything that a GroupEffects goes by.
using HeardGroups = std::array<HeardGroup, rowCount>;

/// Takes over what lets sound into an effect on Send, and into a delay or a reverb: its sends and its On. Both have the
/// same effects.
void takeWaysIn(HeardRack& rack, const HeardRack& from);
void takeWaysIn(std::span<HeardEffect> chain, HeardChain from);
void takeWaysIn(HeardGroups& groups, const HeardGroups& from);

/// Sets the one with this place in effectControls(). Does nothing when the effect is of another kind.
void writeToEffect(HeardEffect& effect, std::size_t control, HeardValue value);

HeardDelay asHeard(const Delay& delay);
HeardReverb asHeard(const Reverb& reverb);
HeardFilter asHeard(const TrackFilter& filter);
HeardEq asHeard(const Eq& eq);
HeardCompressor asHeard(const Compressor& compressor);
HeardTubeDrive asHeard(const TubeDrive& drive);
HeardPumper asHeard(const Pumper& pumper);
HeardAmp asHeard(const Amp& amp);
HeardFuzz asHeard(const Fuzz& fuzz);
HeardTinySpeaker asHeard(const TinySpeaker& pedal);
HeardCrusher asHeard(const Crusher& crusher);
HeardVinyl asHeard(const Vinyl& vinyl);
HeardDistortion asHeard(const Distortion& distortion);
HeardRingMod asHeard(const RingMod& ringMod);
HeardChorus asHeard(const Chorus& chorus);
HeardFlanger asHeard(const Flanger& flanger);
HeardMaximizer asHeard(const Maximizer& maximizer);
HeardGate asHeard(const Gate& gate);
HeardStutter asHeard(const Stutter& stutter);
HeardTremolo asHeard(const Tremolo& tremolo);

/// As the song has it, without any automation. Safe on the sound thread.
HeardRack rackOf(const Song& song);
HeardMaster chainOf(const MasterPlaces& effects);
HeardGroup chainOf(const GroupPlaces& effects);
HeardGroups groupEffectsOf(const Song& song);

} // namespace iconsequence
