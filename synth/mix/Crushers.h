#pragma once

#include "synth/mix/BassSplit.h"
#include "synth/mix/HalfBand.h"
#include "synth/mix/LaneRests.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace iconsequence {

/// What Bits, Rate, Jitter, Tone, Clean bass and Volume make of the sound at one moment.
struct CrusherKnobs {
    float framesPerHold = 1; ///< So long each held sample stays. At 1 and without jitter, every sample counts.
    float jitter = 0;        ///< Up to 1, where the moment of a sample is up to half of framesPerHold early or late.
    float steps = 0;         ///< So many steps of loudness there are up to 0 dB. 0 for as many as the sound has.
    float dull = 0;          ///< How much of the top goes away. At 0, nothing at all.
    float gain = 1;
    float cleanBass = 0; ///< At 1, all that lies below the split goes past uncrushed.
    BassSplit::Point split{};
};

/// What the crushers need to know about the sample rate.
struct CrusherRates {
    explicit CrusherRates(double sampleRate);

    /// `hertz` says how many samples are held each second. Jitter and Tone are in percent, and Volume in decibels.
    CrusherKnobs knobsFor(int bits, int hertz, float jitter, float tone, float volume) const;

    /// A sound that jumps between two samples cannot be written down as a jump, or it would have tones that belong to
    /// the sample rate. So this many samples around it differ a little from a plain jump.
    static constexpr std::size_t samplesOfJump = 6;
    using Jump = std::array<float, samplesOfJump>;

    /// What to add to each of them for a jump of 1. The jump is `early` before the fourth of them, from 0 to 1.
    Jump jumpAt(float early) const;

    static constexpr std::size_t partsOfLoudness = 4;

    double sampleRate;
    int framesOfRest; ///< So long after the last sound, nothing is left that anybody could hear.
    int framesOfPart;  ///< The loudest point counts for `partsOfLoudness` of these parts, and then it falls.
    float louderLasts; ///< What is left of it after each frame of its fall.
    float stillStep;   ///< The share of the way that direct current goes in one frame.

private:
    static constexpr std::size_t placesInSample = 64;
    using Jumps = std::array<Jump, placesInSample + 1>;

    /// They are the same at every sample rate. They are made only once, because that takes long, and the sound thread
    /// makes a new crusher when another song comes.
    static const Jumps& allJumps();

    const Jumps* jumps;
};

/// Holds samples of each side of four tracks and counts their loudness in steps, as an old console did. The false tones
/// that this makes are what a person wants to hear, so only Tone takes any of them away. But they belong to the rate of
/// the console alone. Each sample is taken and each jump is written down at its exact time, so that a song sounds the
/// same at another sample rate.
///
/// The steps of loudness are as far apart as on a real console, but never farther than seven tenths of the sound. So a
/// quiet sound gets rough and does not just go away, and a tail fades until there is silence.
class Crushers {
public:
    static constexpr std::size_t mostFrames = 32;
    using Knobs = CrusherKnobs;
    using Rates = CrusherRates;

    /// Everything comes out so many frames late, because a jump begins to show before it is there.
    static constexpr std::size_t framesLate = 4;

    /// A few frames, each with all lanes. A sound of 1 is as loud as 0 dB. `inside` fades from the sound as it comes in
    /// to what goes through here. Of that, `amounts` is the share that gets crushed, and the rest goes past.
    struct Stretch {
        std::array<Lanes, mostFrames> sounds{};
        std::array<Lanes, mostFrames> inside{};
        std::array<Lanes, mostFrames> amounts{};
    };

    /// Changes the sounds where they are. There is one of the knobs for each frame.
    void letThrough(Stretch& stretch, std::span<const CrusherKnobs> knobs, const CrusherRates& rates);

    /// Whether nothing would come any more without a new sound.
    bool isSilent(const CrusherRates& rates) const;

private:
    static constexpr std::size_t framesKept = 8; ///< A power of 2, so that places in the rings are quick to work out.
    static constexpr std::size_t trackSides = 2;
    using Ring = std::array<Lanes, framesKept>;

    /// The two together are the sound, with its phase turned by the split.
    struct Divided {
        std::array<Lanes, mostFrames> crushed;
        std::array<Lanes, mostFrames> bass;
    };

    void startAnew(std::size_t lane, const CrusherRates& rates);
    void divide(std::span<const Lanes> sounds, std::span<const CrusherKnobs> knobs, Divided& divided);
    void hold(std::size_t track, const CrusherKnobs& knobs, const CrusherRates& rates);
    void takeNext(std::size_t track, const CrusherKnobs& knobs, const CrusherRates& rates);
    void followLoudness(const Lanes& sound, const CrusherRates& rates);
    void beginPartOfLoudness(std::size_t track);
    static std::size_t at(std::size_t place) { return place % framesKept; }

    LaneRests rests;
    std::size_t now = 0; ///< Counts the frames, for the places in the rings.
    Ring past{};     ///< Of what gets crushed.
    Ring pastBass{}; ///< Of what goes past, with Clean bass.
    BassSplit split;
    Ring heldLater{};  ///< What is held when each of the next frames comes out.
    Ring jumpsLater{}; ///< What the jumps add to it.
    Lanes held{};

    /// How far the sound has gone up or down lately. The loudest point counts for some milliseconds, so that the steps
    /// keep their size within a low wave. Then it falls fast, so that a soft note right after a loud one is not lost.
    Lanes loudest{};
    Lanes loudestInPart{}; ///< In the part that is under way.
    Lanes loudestBefore{}; ///< In all of the parts before.
    std::array<Lanes, CrusherRates::partsOfLoudness - 1> partsBefore{};
    std::array<int, laneCount / trackSides> framesInPart{};
    std::array<std::size_t, laneCount / trackSides> partsDone{};

    Lanes dulled{};
    Lanes still{}; ///< Direct current. A thin pulse gets some, because its low side is less than one step.

    /// When each track takes its next sample, in frames from the one before last.
    std::array<float, laneCount / trackSides> untilNext{};

    /// How much later than the even beat of Rate the last sample was, as a share of framesPerHold. The next one counts
    /// from that beat again. So the shakes never add up, and a sound keeps its pitch.
    std::array<float, laneCount / trackSides> lateness{};
    std::array<std::uint64_t, laneCount / trackSides> samplesTaken{}; ///< Since the track started anew.
};

} // namespace iconsequence
