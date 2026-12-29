#pragma once

#include "RunningPieces.h"
#include "synth/mix/WatchedSends.h"

namespace iconsequence::mixer {

// The sound that went into a delay in the last steps, as the ears got it. For each part of a step, it is known how loud
// it was. The parts go away from the sound as the time goes by, also after a stop, and also when the tempo changes.
class SentHistory {
public:
    using Clock = LiveEngine::Clock;

    struct Loudness { // 1 is 0 dB on a track.
        float left = 0, right = 0;
    };

    static constexpr int partsInStep = 16;
    static constexpr size_t partCount = 34 * partsInStep; // A little more than the picture shows.

    // See RunningPieces::next(). Sound says itself how long a step was. While none comes, a step takes the seconds that
    // one of the song takes now. Returns true when something has moved that can be seen.
    bool update(std::vector<SentPiece> workedOut, Clock::time_point now, double delaySeconds, double stepOfSong);

    // For when another song or another delay has come into view.
    void clear();

    // The newest first. That one has only begun, and each of the others is one part older than the one before it.
    const std::deque<Loudness>& parts() const { return shown; }
    // So many steps ago the newest one began.
    float ageOfNewest() const { return static_cast<float>(partBegun) / partsInStep; }

    // What went in so many steps ago.
    Loudness at(float stepsAgo) const;

private:
    void add(const SentPiece&, double stepSeconds);

    static constexpr double longestStep = 2 * 60.0 / Tempo::lowest / 4; // In seconds, at half speed.
    RunningPieces<SentPiece> running{
        static_cast<size_t>(longestStep * WatchedSends::piecesPerSecond) * partCount / partsInStep};
    std::deque<Loudness> shown = std::deque<Loudness>(partCount);
    double partBegun = 0; // How much of the newest one is over.
    bool isEmpty = true; // Of all that can be seen.
};

} // namespace iconsequence::mixer
