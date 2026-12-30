#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/instruments/Random.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/RoundsInSong.h"
#include "synth/mix/SmoothGain.h"

#include <cstdint>
#include <optional>

namespace iconsequence {

/// The wave with which Wobble moves the cutoff of a filter. It has the shapes of the LFO of a sound.
///
/// While the song plays, it goes by the place in the song, so each place sounds the same whenever it is played. With
/// Sync, waves of up to 16 steps begin with each pattern. Longer ones do not fit into every pattern, so they go on from
/// one to the next through the whole song, and so do all without Sync. While the song stands still, the wave goes on by
/// itself, and the first sound after a short silence begins a new one.
///
/// A shape that jumps takes 6 ms for it, and has arrived when the next part of the wave begins. So does the wave when
/// the song jumps. Safe on the sound thread.
class FilterWobble {
public:
    explicit FilterWobble(double sampleRateToUse);

    /// Counts for what comes next. It moves there without a click. `stepFramesNow` is the length of a step, with half
    /// speed, also while the song stands still.
    void follow(const HeardFilter& filter, double stepFramesNow);

    /// Is at once where it was going.
    void arrive();

    /// Whether it moves the cutoff at all.
    bool isUsed() const { return !amount.isStill() || amount.now() != 0; }

    /// Comes before next(), with the place of the first frame. It is empty while the song stands still.
    void beginBlock(const std::optional<PlaceInPattern>& place) { waves.beginBlock(place); }

    /// How many octaves it moves the cutoff up in this frame. `isHeard` says whether any sound goes into the filter.
    float next(const std::optional<PlaceInPattern>& place, int frame, bool isHeard);

    /// Nobody hears it now, so it is at once where it should be when somebody does again.
    void rest();

    /// Whether the next sound begins a new wave, unless the song plays.
    bool isAtRest() const { return quietFrames == framesUntilRest; }

private:
    /// A moment in a wave, in the direction in which it goes.
    struct Moment {
        double share;        ///< Of the wave, from 0 up to 1.
        std::int64_t number; ///< Of the wave. Random has a value for each.
        std::int64_t toNext; ///< What the next wave has more.
        double frames;       ///< How long the wave is.
    };

    Moment momentOf(const RoundsInSong::Moment& moment, const PlaceInPattern& place) const;
    double nextInSong(const PlaceInPattern& place, int frame);
    double nextWithoutSong(bool isHeard);
    void goOnFrom(const Moment& moment);
    double valueAt(const Moment& moment) const;
    double startOf(std::int64_t number) const;

    double sampleRate;
    int framesUntilRest;
    double mostPerFrame; ///< So far the wave may move in one frame.
    TrackFilter::Shape shape = TrackFilter::Shape::sine;
    RandomStream random{0x776F62626C65}; ///< The same in each run.
    SmoothGain amount;                   ///< In octaves to each side. Less than 0 turns the wave upside down.

    RoundsInSong waves;
    double framesWithoutSong = 1; ///< The length of a wave then.
    Moment ahead{0, 0, 1, 1};     ///< Where the wave is in the next frame, if the song stands still then.
    int quietFrames;              ///< In a row, while the song stands still.

    double value = 0;
    bool jumps = true; ///< Nobody hears it now, so the next frame has its value at once.
};

} // namespace iconsequence
