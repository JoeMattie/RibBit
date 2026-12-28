#pragma once

#include "../sound/UntilHeard.h"
#include "synth/mix/WatchedCompressor.h"

#include <vector>

namespace iconsequence::mixer {

// The last seconds of what went through the compressor on screen, as the ears got it. It runs on evenly, also while no
// sound comes, so that the picture runs empty then.
class SquashHistory {
public:
    using Clock = LiveEngine::Clock;

    static constexpr int seconds = 4;
    static constexpr size_t pieceCount = seconds * WatchedCompressor::piecesPerSecond;
    static constexpr float quietest = -36; // In decibels. Whatever is softer cannot be seen.

    // Call this whenever it can be drawn again. `workedOut` comes from WatchedCompressor::takeNew(), and the delay from
    // HeardPlayhead. Returns true when something has moved that can be seen.
    bool update(std::vector<CompressedPiece> workedOut, Clock::time_point now, double delaySeconds);

    // For when another song or another compressor has come into view.
    void clear();

    // The oldest first, and always as many as there can be.
    const std::vector<CompressedPiece>& pieces() const { return shown; }

    // In decibels: how much goes away at this moment, and the most of the last second.
    float squashedNow() const;
    float mostSquashed() const;

    // Of all that is shown, in decibels. Empty while there is nothing to see.
    struct Loudest {
        float before, after;
    };
    std::optional<Loudest> loudest() const;

private:
    float mostSquashedIn(double lastSeconds) const;

    UntilHeard<std::vector<CompressedPiece>> waiting;
    std::deque<CompressedPiece> heard; // It can already be heard, but its place in the picture has not come yet.
    std::vector<CompressedPiece> shown = std::vector<CompressedPiece>(pieceCount);
    bool isEmpty = true; // Of all that can be seen.
    double due = 0;      // So many pieces should run in by now.
    std::optional<Clock::time_point> lastUpdate, lastHeard;
};

float inDecibels(float level); // 1 is 0 dB, and nothing is far below all that can be seen.

} // namespace iconsequence::mixer
