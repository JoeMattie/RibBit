#include "synth/voices/NoteLoudness.h"

#include "synth/voices/HeldTime.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace iconsequence {

namespace {

constexpr double silence = 0.00001; // 100 dB down, where a voice ends.

double lengthOf(const InstrumentSound& sound, double msPerStep)
{
    constexpr double framesPerMs = 1e6; // So many that rounding to whole ones does not matter.
    HeldTime held;
    held.prepare(1000 * framesPerMs);
    held.start(0);
    held.setStepLength(msPerStep * framesPerMs);
    const std::int64_t frames = held.framesLeft(sound);
    return frames == HeldTime::forever ? std::numeric_limits<double>::infinity()
                                       : static_cast<double>(frames) / framesPerMs;
}

/// What is left of the loudness after a part of the time in which it goes 60 dB down.
double leftAfter(double part)
{
    static const double sixtyDecibelsDown = std::log(0.001); // This and std::exp() are quicker than std::pow().
    return part > 0 ? std::exp(part * sixtyDecibelsDown) : 1;
}

} // namespace

NoteLoudness::NoteLoudness(const InstrumentSound& sound, double msPerStep)
    : attack(sound[Control::attack]), decay(sound[Control::decay]), sustain(sound[Control::sustain] / 100.0),
      release(sound[Control::release]), length(lengthOf(sound, msPerStep)), letGo(length)
{
}

float NoteLoudness::at(double ms) const
{
    const double held = std::min(ms, letGo);
    const double rise = std::min(1.0, held / attack);
    const double fall = leftAfter((held - attack) / decay);
    return static_cast<float>(rise * (sustain + (1 - sustain) * fall) * leftAfter((ms - letGo) / release));
}

bool NoteLoudness::isHeldAt(double ms) const
{
    constexpr double roundingError = 1e-6;
    const bool hasEnded = isDyingAwayAt(ms) && at(ms) < silence;
    return ms <= letGo + roundingError && !hasEnded;
}

bool NoteLoudness::isDyingAwayAt(double ms) const
{
    return ms > letGo || (ms > attack && sustain < silence);
}

} // namespace iconsequence
