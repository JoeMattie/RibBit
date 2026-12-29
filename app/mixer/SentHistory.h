#pragma once

#include "RunningPieces.h"
#include "synth/mix/WatchedSends.h"

namespace iconsequence::mixer {

// The sound that went into a delay or a reverb a short time ago, as the ears got it. It is known how loud each part of
// it was. The parts go away from the sound as the time goes by, also after a stop, and also when the tempo changes.
class SentHistory {
public:
    using Clock = LiveEngine::Clock;

    struct Loudness { // 1 is 0 dB on a track or on Master.
        float left = 0, right = 0;
    };

    enum class Unit { step, second }; // What all times here are counted in.
    static constexpr int partsInStep = 16, partsInSecond = WatchedSends::piecesPerSecond;

    explicit SentHistory(Unit);

    // See RunningPieces::next(). Sound says itself how long a step was. While none comes, a step takes the seconds that
    // one of the song takes now. Returns true when something has moved that can be seen.
    bool update(std::vector<SentPiece> workedOut, Clock::time_point now, double delaySeconds, double stepOfSong);

    // For when another song or another delay has come into view.
    void clear();

    // Whether nothing can be seen of any sound.
    bool isSilent() const { return isEmpty; }

    // The newest first. That one has only begun, and each of the others is one part older than the one before it.
    const std::deque<Loudness>& parts() const { return shown; }
    // So long ago the newest one began.
    float ageOfNewest() const { return static_cast<float>(partBegun) / static_cast<float>(partsInUnit()); }

    // What went in so long ago.
    Loudness at(float ago) const;
    // The same for a stretch of time. It has no steps from one part to the next.
    Loudness loudestBetween(float ago, float longerAgo) const;

private:
    int partsInUnit() const { return unit == Unit::step ? partsInStep : partsInSecond; }
    void add(const SentPiece&, double secondsOfUnit);

    Unit unit;
    RunningPieces<SentPiece> running;
    std::deque<Loudness> shown;
    double partBegun = 0; // How much of the newest one is over.
    bool isEmpty = true; // Of all that can be seen.
};

} // namespace iconsequence::mixer
