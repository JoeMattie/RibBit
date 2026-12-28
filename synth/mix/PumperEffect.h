#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/WatchedPlaces.h"

#include <array>
#include <cstdint>
#include <optional>

namespace iconsequence {

/// The sound of a Pumper. It ducks all that goes through by the place in the song alone and never listens to it, so
/// each place sounds the same whenever it is played.
///
/// Where it does nothing, it gives back the exact samples. It holds no sound, and nothing comes later than before. Safe
/// on the sound thread.
class PumperEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = std::array<HeardValue, trackCount>;

    explicit PumperEffect(double sampleRateToUse);

    /// Counts for what comes next. It moves there without a click. A new PumperEffect starts there at once.
    void follow(const HeardPumper& pumper, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();

    /// Changes the tracks where they are. `place` is that of the first frame, and no step may begin after that. It is
    /// empty while the song stands still. Then the sound comes back and stays whole.
    ///
    /// `shown` is for the screen. It gets the duck also while no track goes through, because the song alone makes it.
    /// After leave(), it stays as it is.
    void letThrough(
        const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, Squash* shown = nullptr);

    /// Is at once where it was going, also with the amounts. That clicks while anything goes through a track.
    void arrive();

    /// Whether anything of a track goes through. After leave(), that goes on for a moment.
    bool hasTracks() const;

    /// Whether the sound is whole, so that whatever comes next is not still on its way back.
    bool isAtRest() const { return gain == 1; }

private:
    /// In ticks from the start of the pattern. It begins on its beat, whatever the shift is.
    struct Round {
        double begins;
        double ticks;
    };

    /// The form of a duck, which can be on its way to other settings. All in shares of a round but the shape.
    struct Duck {
        double attack;
        double hold;
        double release;
        double shape;
        double shift;
    };

    void set(const HeardPumper& wanted);
    void moveTo(const Amounts& amounts);
    void followRounds(const std::optional<PlaceInPattern>& place);
    void letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, int start, int frames);
    float next(const std::optional<PlaceInPattern>& place, int frame);
    float gainUnheard(const std::optional<PlaceInPattern>& place, int frame) const;
    double openness(const PlaceInPattern& place, int frame, const Duck& duck) const;
    double openness(const PlaceInPattern& place, const Round& round, double tick, const Duck& duck) const;
    Round roundOf(const PlaceInPattern& place, int step, double roundsAhead) const;

    double sampleRate;
    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< Until leave().
    HeardPumper settings = asHeard(Pumper{});
    std::array<SmoothGain, trackCount> amountOf;

    int steps = 1;     ///< Of a round, with Sync.
    double period = 1; ///< Of a round in frames, without Sync.
    SmoothGain depth;  ///< From 0 to 1, as the others.
    SmoothGain attack;
    SmoothGain hold;
    SmoothGain release;
    SmoothGain shape;
    SmoothGain shift;

    // Without Sync, see followRounds().
    double ahead = 0;                     ///< Of where the song has the round, in rounds.
    double ticksBefore = 1;               ///< Of a round in the last block.
    std::optional<std::uint32_t> stretch; ///< Of the song in the last block. Empty while nobody heard this.

    float gain = 1;
    bool jumps = true; ///< Nobody hears it now, so the next frame has its gain at once.
};

} // namespace iconsequence
