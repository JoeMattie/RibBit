#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/RoundsInSong.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace iconsequence {

/// The form of the waves of a Tremolo, which can be on its way to other settings. All from 0 to 1.
struct TremoloWave {
    double depth;
    double shape;
    double stereo;
};

/// How much of a sound goes through on each side, from 0 to 1.
struct TremoloGains {
    float left = 1;
    float right = 1;
};

/// A wave begins at each whole number of `share`, and is loud there. `shortestTurn` is the least share of a wave in which
/// it gets quiet or loud again. The pedal draws its waves with this too.
TremoloGains gainsInWave(const TremoloWave& wave, double share, double shortestTurn);

/// Gains for the 16-step rhythm at `stepPhase` (continuous step count from the start of the pattern, wrapping modulo
/// `stepLevels.size()`). `shortestTurn` is the least share of one step over which a level change ramps.
TremoloGains gainsInSteps(
    const TremoloWave& wave, std::span<const float> stepLevels, double stepPhase, double shortestTurn);

/// The sound of a Tremolo. While the song plays, its wave goes by the place in the song, so each place sounds the same
/// whenever it is played. Each wave begins to be loud on its beat, also when the song goes backwards. Without Sync, a
/// new Speed or tempo within a pattern counts too, until the next pattern. While the song stands still, the wave goes
/// on by itself, and the first sound after a short silence begins a new one.
///
/// Where it does nothing, it gives back the exact samples. It holds no sound, and nothing comes later than before. Safe
/// on the sound thread.
class TremoloEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = std::array<HeardValue, trackCount>;

    explicit TremoloEffect(double sampleRateToUse);

    /// Counts for what comes next. It moves there without a click. A new TremoloEffect starts there at once.
    /// `stepFramesNow` is the length of a step, with half speed, also while the song stands still.
    void follow(const HeardTremolo& tremolo, const Amounts& amounts, double stepFramesNow);

    /// All tracks go past it from now on, also without a click.
    void leave();

    /// Changes the tracks where they are. `place` is that of the first frame, and no step may begin after that. It is
    /// empty while the song stands still.
    void letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place);

    /// Is at once where it was going, also with the amounts. That clicks while anything goes through a track.
    void arrive();

    /// Whether anything of a track goes through. After leave(), that goes on for a moment.
    bool hasTracks() const;

    /// Whether the next sound begins a new wave, if the song still stands still then.
    bool isAtRest() const { return quietFrames == framesUntilRest; }

    /// Current active step index (0..patternLength-1) while Steps is on and playing, or -1 when inactive/at rest.
    std::int32_t activeStep() const { return activeStepNow; }

private:
    static constexpr int mostAtOnce = 32;

    /// A moment in a wave.
    struct Moment {
        double share;  ///< Of the wave, since it began to be loud.
        double frames; ///< How long the wave is.
    };

    /// A moment in the step rhythm.
    struct StepMoment {
        double phase;  ///< Continuous step position, increasing in the direction of play.
        double frames; ///< How long one step is.
    };

    struct StepPlace {
        StepMoment now;
        std::optional<StepMoment> next;
        double over = 0;
    };

    void set(const HeardTremolo& wanted);
    void moveTo(const Amounts& amounts);
    void letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, int start, int frames);
    bool hasSound(const TrackBlocks& tracks, int frame) const;
    TremoloGains next(const PlaceInPattern& place, int frame);
    TremoloGains nextWithoutSong(bool isHeard);
    TremoloGains nextSteps(const PlaceInPattern& place, int frame);
    TremoloGains nextStepsWithoutSong(bool isHeard);
    StepPlace stepPlaceAt(const PlaceInPattern& place, int frame) const;
    std::span<const float> activeSteps() const;
    TremoloWave nextWave();
    TremoloGains gainsAt(const Moment& moment, const TremoloWave& wave) const;
    void moveGains(const TremoloGains& aim);
    void rest();

    double sampleRate;
    int moveFrames;
    int framesUntilRest;
    float mostPerFrame; ///< So far the gain of a side may move in one frame.
    bool isNew = true;
    bool isIn = false; ///< Until leave().
    HeardTremolo settings = asHeard(Tremolo{});
    std::array<SmoothGain, trackCount> amountOf;

    RoundsInSong waves;
    RoundsInSong::Length length;
    double stepFrames = 1;
    SmoothGain depth; ///< From 0 to 1, as the next two.
    SmoothGain shape;
    SmoothGain stereo;
    int patternLength = static_cast<int>(tremoloStepCount);
    std::array<float, tremoloStepCount> stepLevels{};

    double shareNext = 0;     ///< Where the wave is in the next frame, if the song stands still then.
    double stepPhaseNext = 0; ///< Where the step rhythm is in the next frame, if the song stands still then.
    int quietFrames;          ///< In a row, while the song stands still.

    TremoloGains gains;
    bool jumps = true; ///< Nobody hears it now, so the next frame has its gains at once.
    std::int32_t activeStepNow = -1;
    bool wasInSong = false;
};

} // namespace iconsequence
