#pragma once

#include "synth/mix/HalfBand.h"
#include "synth/mix/HigherRate.h"
#include "synth/mix/LaneRests.h"
#include "synth/mix/SoftBend.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// What Drive, Fuzz, Tone, Volume, Octave and Starve make of the stages at one moment.
struct FuzzKnobs {
    float clean = 1; ///< How much of what goes through stays as it was.
    float dirty = 0; ///< How much of it comes out of the stages.
    float firstGain = 1;
    float softBelow = 1; ///< A sound that is quieter than this fades as it did without the Fuzz, and louder ones hold.
    float gapAbove = 0;  ///< The gap goes so far, as a share of how loud the sound is.
    float gapBelow = 0;
    float thinnedStep = 1;
    float thinning = 0;
    float dark = 1;
    float bright = 0;
    float octave = 0; ///< Share of the upper-octave signal blended into the first stage, from 0 to 1.
    float starve = 0; ///< Fixed dying-battery bias gap, from 0 to 1.
};

/// What the stages need to know about the sample rate.
struct FuzzRates {
    explicit FuzzRates(double sampleRate);

    /// In percent, and in decibels.
    FuzzKnobs knobsFor(
        float drive, float fuzz, float tone, float volume, float octave = 0, float starve = 0) const;

    /// Each is the share of the way that a filter goes in one of the moments at which the stages work. The last four
    /// do it only once for each sample.
    struct Steps {
        float softened;
        float firstRounded;
        float secondRounded;
        float louder;
        float quieter;
        float dark;
        float bright;
        float direct;
        float octaveHigh;
        float octaveLow;
        float octaveDirect;
        float starveAttack;
        float starveHold;
        float starveSag;
        float still;
        float dull;
        float power;
        float sudden;
    };

    std::size_t momentsInFrame; ///< So often the stages work for each sample.
    double momentsInSecond;
    int framesOfRest; ///< So long after the last sound, nothing is left that anybody could hear.
    Steps steps;
};

/// Lets four tracks go through two stages in a row. Each bends the sound softly and rounds off the highs that this
/// makes, and most of the low end stays. Then Tone goes from a dark way to a bright one. Halfway both are open, and
/// the mids between them are quieter.
///
/// Fuzz takes the first stage apart into a half for each side. The further they are from each other, the wider is the
/// gap around 0 in which nothing comes through. It goes along with how loud the sound is. Then only the peaks of a wave
/// are left, and two notes tear each other.
///
/// All that comes out of the stages is about equally loud. So it is measured how loud a sound is before and after, and
/// evened out. But a note that dies away gets quieter much more slowly than before, the more so with more Drive, until
/// it no longer drives the stages. A quiet track comes out louder and a loud one a little quieter, and no noise comes
/// up between two notes.
class Fuzzes {
public:
    static constexpr std::size_t mostFrames = HigherRate::mostFrames;
    using Knobs = FuzzKnobs;
    using Rates = FuzzRates;

    /// A few frames, each with all lanes. A sound of 1 is as loud as 0 dB. `inside` fades from the sound as it comes in
    /// to what goes through here. Of that, `amounts` is the share that the stages get, and the rest goes past them.
    struct Stretch {
        std::array<Lanes, mostFrames> sounds{};
        std::array<Lanes, mostFrames> inside{};
        std::array<Lanes, mostFrames> amounts{};
    };

    /// Changes the sounds where they are. There is one of the knobs for each frame.
    void letThrough(Stretch& stretch, std::span<const FuzzKnobs> knobs, const FuzzRates& rates);

    /// Whether nothing would come any more without a new sound.
    bool isSilent(const FuzzRates& rates) const;

private:
    /// How loud a sound is. The highs count more, as they do for the ear.
    struct Loudness {
        Lanes still{}; ///< Direct current, which nobody hears.
        Lanes dull{};
        Lanes power{};
    };

    struct State {
        Lanes low{};
        Lanes softened{}; ///< What goes into the first stage.
        Lanes peak{};
        Lanes level{}; ///< Goes along with the peak, without its jumps.
        SoftBend above;
        SoftBend below;
        Lanes first{};
        SoftBend second;
        Lanes both{};
        Lanes dark{};
        Lanes belowBright{};
        Lanes direct{};
        Loudness in;
        Loudness out;
        Lanes suddenIn{}; ///< The power that came in, but it knows at once that a note begins.
        Lanes driven{};   ///< How far the stages were driven, from 0 to 1. In a rest it falls with the loudness.
    };

    /// Kept separate from State so the 0%/0% fast path copies and touches only State.
    struct ExtrasState {
        Lanes octaveHigh{};
        Lanes octaveLow{};
        Lanes octaveLast{};
        Lanes octaveDirect{};
        Lanes starveLast{};
        Lanes starveHold{};
        Lanes starveSag{};
        Lanes starveBias{};
        Lanes stageIn{};
        bool hadExtras = false;
    };

    /// What makes the sound out of the stages as loud as it is to be.
    static Lanes evenedOut(const State& now, const FuzzKnobs& knobs);
    static Lanes evenedOutWithStarve(const State& now, const FuzzKnobs& knobs);
    void bendTwice(std::span<Lanes> moments, std::span<const Lanes> amounts, std::span<const FuzzKnobs> knobs,
        const FuzzRates& rates);
    void bendTwiceWithExtras(std::span<Lanes> moments, std::span<const Lanes> amounts, std::span<const FuzzKnobs> knobs,
        const FuzzRates& rates);
    void forget(std::size_t lane);

    LaneRests rests;
    HigherRate higherRate;
    State state;
    ExtrasState extras;
};

} // namespace iconsequence
