#pragma once

#include "synth/mix/StereoBlock.h"

#include <cstdint>
#include <vector>

namespace iconsequence {

/// Keeps the mix from getting harsh when loud tracks add up. It looks a little ahead, so that it can turn
/// the level down smoothly before a peak comes. 100 ms after the peak, the level is back to normal. Because
/// it looks ahead, all sound comes out delayFrames() late. Sound that stays below the ceiling is not changed
/// otherwise.
class Limiter {
public:
    static constexpr float ceiling = 0.89125f; ///< No sample is ever above it. This is -1 dBFS.

    /// 2 ms in whole samples.
    static int delayFrames(double sampleRate);

    explicit Limiter(double sampleRate);

    int delayFrames() const { return static_cast<int>(window) - 1; }

    void process(StereoBlock block);

private:
    // Gains are whole numbers, so that adding them up for hours loses nothing.
    using Gain = std::int64_t;
    static constexpr Gain full = Gain{1} << 30;

    static Gain gainFor(float loudest);
    Gain lowestInWindow(Gain newest);

    std::size_t window; ///< How many samples it looks at together: the delay, and the newest one.
    std::uint64_t frame = 0;

    std::vector<float> waitingLeft;
    std::vector<float> waitingRight;

    /// The gains that may still become the lowest in the window, from low to high.
    struct Candidate {
        Gain gain;
        std::uint64_t frame;
    };
    std::vector<Candidate> candidates; ///< Used in a circle.
    std::uint64_t firstCandidate = 0;
    std::uint64_t endOfCandidates = 0;

    Gain recoveryFrames;
    Gain recovering = full;
    Gain rise = 0; ///< Per sample. It takes recoveryFrames from the last gain that was needed to full.
    std::vector<Gain> recent; ///< The gains whose average is used, in a circle.
    Gain sum;
};

} // namespace iconsequence
