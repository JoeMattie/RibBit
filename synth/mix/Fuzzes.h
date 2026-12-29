#pragma once

#include "synth/mix/EqDesign.h"
#include "synth/mix/HalfBand.h"
#include "synth/mix/HigherRate.h"
#include "synth/mix/LaneRests.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// What Drive, Fuzz, Tone and Volume make of the corners at one moment.
struct FuzzKnobs {
    float clean = 1; ///< How much of what goes through stays as it was.
    float dirty = 0; ///< How much of it has been cut off.
    float gain = 1;
    float gapAbove = 0; ///< The gap goes so far, as a share of how loud the sound is.
    float gapBelow = 0;
    float toneStep = 1;
};

/// What the corners need to know about the sample rate.
struct FuzzRates {
    explicit FuzzRates(double sampleRate);

    /// In percent, and in decibels.
    FuzzKnobs knobsFor(float drive, float fuzz, float tone, float volume) const;

    /// Each is the share of the way that a filter goes in one of the moments at which the corners work. The last three
    /// do it only once for each sample.
    struct Steps {
        float thinned;
        float rounded;
        float louder;
        float quieter;
        float direct;
        float still;
        float dull;
        float power;
    };

    std::size_t momentsInFrame; ///< So often the corners work for each sample.
    double momentsInSecond;
    int framesOfRest; ///< So long after the last sound, nothing is left that anybody could hear.
    Steps steps;
    EqCoefficients buzz;
    EqCoefficients hollow;
};

/// Cuts off each side of four tracks at a hard corner. Before that, most of the low end goes out, so that a low note
/// buzzes and does not just get square. After it, a buzz comes up and the middle goes down. Fuzz opens a gap around 0
/// that goes along with the sound. Then only the peaks of a wave come through, and two notes tear each other.
///
/// All that comes out of a corner is about equally loud. So it is measured how loud a sound is before and after, and
/// evened out. A sound then stays as loud as it was with any setting, a fader still makes its track quieter, and no
/// noise comes up between two notes.
class Fuzzes {
public:
    static constexpr std::size_t mostFrames = HigherRate::mostFrames;
    using Knobs = FuzzKnobs;
    using Rates = FuzzRates;

    /// A few frames, each with all lanes. A sound of 1 is as loud as 0 dB. `inside` fades from the sound as it comes in
    /// to what goes through here. Of that, `amounts` is the share that the corners get, and the rest goes past them.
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
    /// Lifts or lowers a part of the sound, as a band of the EQ does.
    struct Bell {
        Lanes first{};
        Lanes second{};
    };

    /// How loud a sound is. The highs count more, as they do for the ear.
    struct Loudness {
        Lanes still{}; ///< Direct current, which nobody hears.
        Lanes dull{};
        Lanes power{};
    };

    struct State {
        Lanes low{};
        Lanes now{}; ///< What goes into the corners, without the lowest and the steepest. Then the two moments before.
        Lanes before{};
        Lanes longBefore{};
        Lanes peak{};
        Lanes level{}; ///< Goes along with the peak, without its jumps.
        Lanes dull{};
        Lanes duller{};
        Bell buzz;
        Bell hollow;
        Lanes direct{};
        Loudness in;
        Loudness out;
    };

    void cut(std::span<Lanes> moments, std::span<const Lanes> amounts, std::span<const FuzzKnobs> knobs,
        const FuzzRates& rates);
    void forget(std::size_t lane);

    LaneRests rests;
    HigherRate higherRate;
    State state;
};

} // namespace iconsequence
