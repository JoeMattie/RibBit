#pragma once

#include "../sound/UntilHeard.h"
#include "synth/mix/WatchedRounds.h"

#include <array>
#include <optional>

namespace iconsequence::mixer {

// One round of a pumper for the picture on its screen: how loud the sound is that goes into it at each point of the
// round, and where the song is. Everything waits until it is heard.
class HeardRound {
public:
    using Clock = LiveEngine::Clock;
    struct Picture {
        std::array<float, WatchedRound::pointCount> loudness{}; // 1 is the loudest of the last few rounds.
        std::optional<float> share; // Where the song is, from 0 at the beat to 1. Empty while nothing should move.

        friend bool operator==(const Picture&, const Picture&) = default;
    };

    void update(const WatchedRound::Seen& workedOut, Clock::time_point now, double delaySeconds);
    void clear(); // For another song.

    // Rounds shorter than a third of a second have no place, because nobody could follow it.
    Picture picture(bool showsPlace) const;

    // How much light is left of the last note of the track that the pumper listens to, from 0 to 1. Notes that come
    // faster than 3 times a second keep all of it, or it would flash.
    float lightOfHit(Clock::time_point now) const;

private:
    void take(const WatchedRound::Seen&, Clock::time_point now);
    void followHits(std::uint32_t count, Clock::time_point now);
    void beginRound();

    UntilHeard<WatchedRound::Seen> waiting;
    WatchedRound::Seen heard;
    std::array<float, 2> loudestBefore{}; // In each of the rounds before the last one.
    std::optional<Clock::time_point> lastShortRounds;

    std::optional<std::uint32_t> hitsBefore; // Empty until the first look, which cannot know when they came.
    std::optional<Clock::time_point> lastHit;
    Clock::time_point litUntil{};
};

} // namespace iconsequence::mixer
