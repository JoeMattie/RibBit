#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/RoundsInSong.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"

#include <array>
#include <optional>

namespace iconsequence {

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

private:
    static constexpr int mostAtOnce = 32;

    struct Sides {
        float left = 1;
        float right = 1;
    };

    /// The form of a wave, which can be on its way to other settings. All from 0 to 1.
    struct Wave {
        double depth;
        double shape;
        double stereo;
    };

    /// A moment in a wave.
    struct Moment {
        double share;  ///< Of the wave, since it began to be loud.
        double frames; ///< How long the wave is.
    };

    void set(const HeardTremolo& wanted);
    void moveTo(const Amounts& amounts);
    void letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, int start, int frames);
    bool hasSound(const TrackBlocks& tracks, int frame) const;
    Sides next(const PlaceInPattern& place, int frame);
    Sides nextWithoutSong(bool isHeard);
    Wave nextWave();
    Sides gainsAt(const Moment& moment, const Wave& wave) const;
    double loudness(double share, double turn) const;
    void moveGains(const Sides& aim);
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

    double shareNext = 0; ///< Where the wave is in the next frame, if the song stands still then.
    int quietFrames;      ///< In a row, while the song stands still.

    Sides gains;
    bool jumps = true; ///< Nobody hears it now, so the next frame has its gains at once.
};

} // namespace iconsequence
