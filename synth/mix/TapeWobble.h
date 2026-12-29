#pragma once

#include <cmath>

namespace iconsequence {

/// How an old tape runs, now a little too fast and now a little too slow. It goes around the right time, so that echoes
/// stay on their steps, and always begins in the same way, so that a song sounds the same each time.
class TapeWobble {
public:
    explicit TapeWobble(double sampleRate);

    /// Frames to add to the time of an echo in the next frame, with a worn tape. Never more than mostFrames().
    float next();
    void restart();

    static int mostFrames(double sampleRate);

private:
    float offsetAt(int frame) const;

    double sampleRate;
    int framesOfRound;
    int framesDone = 0; ///< Of a round.
    float now = 0;
    float step = 0;
};

/// Lets a tape round loud peaks. `wear` goes from 0, which changes nothing, to 1. Never louder than before.
inline float roundedByTape(float sound, float wear)
{
    constexpr float loud = 0.4f; // Somewhat above one ordinary loud note. A peak this high gets 3 dB lower.
    const float share = sound / loud;
    return sound + wear * (sound / std::sqrt(1 + share * share) - sound);
}

} // namespace iconsequence
