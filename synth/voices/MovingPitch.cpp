#include "synth/voices/MovingPitch.h"

#include "synth/voices/Smooth.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr double fadeSeconds = 0.005;

} // namespace

MovingPitch::Shares MovingPitch::sharesIn(int frames, double sampleRate)
{
    constexpr double tuneSeconds = 0.005;
    constexpr double rollSeconds = 0.001; // Quick enough to keep a roll crisp.
    return {
        shareOfWay(frames, tuneSeconds, sampleRate),
        shareOfWay(frames, rollSeconds, sampleRate),
        frames / (fadeSeconds * sampleRate),
    };
}

void MovingPitch::jumpTo(const Wanted& wanted)
{
    played = wanted.pitch;
    tune = wanted.tune;
    rollNote = wanted.rollNote;
    isTooHigh = wanted.pitch > wanted.highest;
    share = isTooHigh ? 0 : 1;
}

void MovingPitch::follow(const Wanted& wanted, const Shares& shares)
{
    const bool isSilent = share == 0;
    if (wanted.pitch > wanted.highest) {
        // It keeps its place in the wave with the pitch it should have, but only once nobody hears it.
        if (isSilent)
            played = wanted.pitch;
        share = stepped(share, 0, shares.fade);
        isTooHigh = true;
        return;
    }
    if (isSilent) {
        tune = wanted.tune;
        rollNote = wanted.rollNote;
    } else if (isTooHigh) {
        // It turns round before it was silent, and moves on from the pitch where it stayed.
        tune = wanted.tune + 12 * std::log2(played / wanted.pitch);
        rollNote = wanted.rollNote;
    }
    isTooHigh = false;
    share = stepped(share, 1, shares.fade);

    tune = moved(tune, wanted.tune, shares.tune);
    rollNote = moved(rollNote, wanted.rollNote, shares.rollNote);
    const double semitonesToGo = wanted.tune - tune + wanted.rollNote - rollNote;
    played = semitonesToGo == 0 ? wanted.pitch : wanted.pitch * std::exp2(-semitonesToGo / 12);
    played = std::min(played, wanted.highest);
}

int MovingPitch::framesUntilFaded(double sampleRate) const
{
    return framesUntilEnd(isTooHigh ? share : 1 - share, 1 / (fadeSeconds * sampleRate));
}

} // namespace iconsequence
