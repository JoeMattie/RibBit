#pragma once

#include "core/model/StepLength.h"
#include "core/playback/PlaceInPattern.h"

#include <algorithm>
#include <cstdint>
#include <optional>

namespace iconsequence {

/// From 0 to 1 without a corner at either end.
inline double sCurve(double share)
{
    const double x = std::clamp(share, 0.0, 1.0);
    return x * x * (3 - 2 * x);
}

/// The place so many twelfths of a step after the start of the pattern, in ticks. The parts of a step share its time,
/// so they are longer or shorter with it when there is shuffle.
double tickOfTwelfth(int twelfth, Shuffle shuffle);

/// Rounds that follow the song, such as from one duck of a Pumper to the next, or from one wave of a Tremolo to the
/// next. They go by the place in the song alone, so each place is the same whenever it is played. Backwards, they run
/// back, and the beat lies at the right edge of its step, where the note begins then. They begin with each pattern, or
/// they go on from one to the next through the whole song. Safe on the sound thread.
class RoundsInSong {
public:
    struct Length {
        bool sync = true; ///< Which of the next two counts.
        /// Of a step. They count from the start of the pattern, so after three thirds comes a step, however long the
        /// song plays. A beat on the beginning of a step is late by the shuffle with it.
        int twelfths = StepLength::twelfthsInStep;
        double frames = 1; ///< A time of its own, whatever the tempo is.
        bool isOfWholeSong = false; ///< Then the first round begins with the song, and for others with each pattern.
        double framesOfJump = 0;    ///< How long Place::over takes before a jump. With 0, it is the whole step.
    };

    struct Moment {
        double share; ///< Of the round, to the right of its beat. A whole number more or less means the same moment.
        double ticks; ///< How long the round is.
        /// Another one for each round in the song, and what the one to the right of it has more. But without Sync, all
        /// rounds that begin with the pattern count as one.
        std::int64_t number = 0;
        std::int64_t toNext = 0;
    };

    /// The next step can be anywhere in a round, as after a jump or at the end of a short pattern. So during the step
    /// before, the sound goes over to where it would be if it were on its way there.
    struct Place {
        Moment now;
        std::optional<Moment> next; ///< Empty when the song ends.
        double over = 0;            ///< How far it has gone over to `next`, from 0 to 1.
    };

    /// Counts at once.
    void follow(const Length& wanted) { length = wanted; }

    /// Comes before at(), with the place of the first frame. It is empty while the song stands still.
    void beginBlock(const std::optional<PlaceInPattern>& place);

    Place at(const PlaceInPattern& place, int frame) const;

    /// Nobody hears it now, so the next block has the round where the song has it.
    void startAfresh() { stretch.reset(); }

private:
    /// In ticks from the start of the pattern.
    struct Round {
        double begins;
        double ticks;
        std::int64_t number = 0;
        std::int64_t toNext = 0;
    };

    /// The one that the step is in at this tick. The step is in the pattern that begins at `start`.
    Round roundOf(
        const PlaceInPattern& place, const PatternStart& start, int step, double tick, double roundsAhead) const;
    Round roundOfWholeSong(
        const PlaceInPattern& place, const PatternStart& start, double tick, double roundsAhead) const;

    Length length;

    // Without Sync, see beginBlock().
    double ahead = 0;                     ///< Of where the song has the round, in rounds.
    double ticksBefore = 1;               ///< Of a round in the last block.
    std::optional<std::uint32_t> stretch; ///< Of the song in the last block. Empty while nobody heard this.
};

} // namespace iconsequence
