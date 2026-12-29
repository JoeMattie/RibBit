#include "synth/mix/TapeWobble.h"

#include <array>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

constexpr int framesAtOnce = 32; // In between, a straight line is near enough.

struct Wave {
    double hertz;
    double seconds; ///< To each side.
};

// The slow ones come from a reel that is not quite round, the fast ones from the motor. Together the pitch of the first
// echo goes up and down by about a third of a semitone at most. Each repeat adds its own wobble to that. Where echoes
// are 250 ms or more apart, it stays below half a semitone. At 125 ms it gets up to about 0.8, and at 62.5 ms to 1.5.
constexpr std::array waves{Wave{0.6, 0.0022}, Wave{1.3, 0.0006}, Wave{6.7, 0.00005}, Wave{9.1, 0.00003}};
constexpr double secondsOfRound = 10; // Then all of them are at the start of a wave again.

} // namespace

TapeWobble::TapeWobble(double sampleRateToUse)
    : sampleRate(sampleRateToUse), framesOfRound(static_cast<int>(secondsOfRound * sampleRateToUse))
{
}

float TapeWobble::next()
{
    if (framesDone % framesAtOnce == 0) {
        now = offsetAt(framesDone);
        step = (offsetAt(framesDone + framesAtOnce) - now) / framesAtOnce;
    }
    const float offset = now;
    now += step;
    framesDone = framesDone + 1 == framesOfRound ? 0 : framesDone + 1;
    return offset;
}

void TapeWobble::restart()
{
    framesDone = 0;
}

float TapeWobble::offsetAt(int frame) const
{
    const double seconds = frame / sampleRate;
    double offset = 0;
    for (const Wave& wave : waves)
        offset += wave.seconds * std::sin(2 * std::numbers::pi * wave.hertz * seconds);
    return static_cast<float>(offset * sampleRate);
}

int TapeWobble::mostFrames(double sampleRate)
{
    double seconds = 0;
    for (const Wave& wave : waves)
        seconds += wave.seconds;
    return static_cast<int>(std::ceil(seconds * sampleRate));
}

} // namespace iconsequence
