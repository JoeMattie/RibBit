#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/FilterFollower.h"
#include "synth/mix/FilterWobble.h"
#include "synth/mix/Headroom.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/Sidechains.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/WatchedSound.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace iconsequence {

/// With 24 dB per octave, a second filter follows the first one. Between them, they share the resonance so that a tone
/// at the cutoff is exactly as loud as with 12 dB, and the peak there is about as wide. A pedal draws its curve with
/// this too. `damping` is that of the one filter with 12 dB, 1 / Q.
struct DampingOfTwo {
    explicit constexpr DampingOfTwo(float damping) : first(1 + firstAtRest * damping), second(damping / first) {}

    float first;
    float second;

private:
    /// Without any resonance, both together are as flat as can be (a Butterworth filter of the 4th order).
    static constexpr float firstAtRest = 0.59945f;
};

/// The sound of a TrackFilter. Each track goes through it by itself, and what goes through is no longer heard
/// without it. Safe on the sound thread.
class FilterEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = std::array<HeardValue, trackCount>;

    /// `zeroDecibels` is the level that a person sees as 0 dB in what goes through. Follow goes by it.
    explicit FilterEffect(double sampleRateToUse, float zeroDecibels = fullLevel);

    /// Counts for what comes next. It moves there without a click. A new FilterEffect starts there at once.
    /// `stepFrames` is the length of a step, with half speed, for Wobble while the song stands still.
    void follow(const HeardFilter& filter, const Amounts& amounts, double stepFrames = 1);

    /// All tracks go past it from now on, also without a click.
    void leave();
    /// Whether it has left, or never came. What still goes through it is on its way out.
    bool hasLeft() const { return !isIn; }

    /// Is at once where it was going. That clicks while anything sounds in it.
    void arrive();

    /// Changes the tracks where they are. `screen` gets what comes out of it, if it is on screen. `place` is that of
    /// the first frame, and no step may begin after that. It is empty while the song stands still. `sidechains` are for
    /// these frames. The track that Follow listens to is silent when it is not in there.
    void letThrough(const TrackBlocks& tracks,
        SoundToScreen screen = {},
        const std::optional<PlaceInPattern>& place = std::nullopt,
        const Sidechains& sidechains = {});

    /// Whether it needs the place in the song.
    bool goesByPlace() const;

    /// Where the cutoff stands after the last frame, in hertz and with all that moves it. 0 when it has left. While
    /// nothing sounds and the song stands still, it is where the settings say.
    float cutoffNow() const;

    /// Turns down what still rings in it, because each track is this much quieter from now on. Where all of them get
    /// quieter by `gain`, Follow opens it as far as before.
    void turnDown(const std::array<float, trackCount>& gains, float gain);

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const;
    /// The same, and Wobble and Follow wait for a new sound, too.
    bool isAtRest() const;

private:
    /// One value for each side of each track.
    using Lanes = std::array<float, 2 * trackCount>;

    /// What the two halves of a filter remember of the sound so far.
    struct Memory {
        Lanes first{};
        Lanes second{};
    };
    /// What a sound is multiplied by before and after the filter, and how much of each Type is heard.
    struct Outputs {
        float before, after, low, band, high;
    };

    void moveTo(const Amounts& amounts);
    void set(const HeardFilter& filter);
    void letThrough(const TrackBlocks& tracks,
        const std::optional<PlaceInPattern>& place,
        std::size_t start,
        std::size_t frames,
        SoundToScreen screen,
        std::span<const float> sidechain);
    bool hasTracks() const;
    bool hasSidechain() const { return settings.sidechain.value() > 0; }
    bool isMoving() const;
    float nextTuning();
    float movedCutoff(float g) const;
    void filter(Lanes& sounds, const Lanes& shares, float g);
    void filterTwice(Lanes& sounds, const Lanes& shares, float g, float k, const Outputs& outputs, float steep);

    double sampleRate;
    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< If not, an amount comes all the way from 0, also while it slides.
    HeardFilter settings = asHeard(TrackFilter{});
    std::array<SmoothGain, trackCount> amountOf;

    SmoothGain tuning;       ///< In octaves, or a long way up would be over in its first moment.
    float settledTuning = 0; ///< Where it goes, no longer in octaves.
    SmoothGain damping;
    SmoothGain inputGain;
    SmoothGain outputGain; ///< The Gain of the filter, no longer in decibels.
    std::array<SmoothGain, 3> typeShares; ///< How much of each Type is heard, because a switch would click.
    SmoothGain steepness;                 ///< From 0 with 12 dB per octave to 1 with 24 dB.
    FilterWobble wobble;
    FilterFollower follower;
    float octavesUp = 0; ///< So far both together move the cutoff in this frame.

    Memory memory;
    Memory memoryOfSecond; ///< It rests with 12 dB, and holds nothing then.
};

} // namespace iconsequence
