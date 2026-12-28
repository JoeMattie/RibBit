#include "synth/voices/HeldTime.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr double roundingError = 1e-6; // Of the doubles here, in samples.

/// The nearest sample, and the later one when two are as near. The player does the same for its steps.
std::int64_t nearestSample(double time)
{
    return static_cast<std::int64_t>(std::floor(time + 0.5 + roundingError));
}

/// The first sample at or after this time.
std::int64_t nextSample(double time)
{
    return static_cast<std::int64_t>(std::ceil(time - roundingError));
}

std::int64_t fromNow(std::int64_t frame, std::int64_t now)
{
    return std::max(std::int64_t{0}, frame - now);
}

} // namespace

void HeldTime::start(double stepsPassed)
{
    frames = framesAtThisTempo = 0;
    stepsBefore = stepsPassed;
}

void HeldTime::setStepLength(double framesPerStep)
{
    if (framesPerStep == stepLength)
        return;
    if (framesAtThisTempo > 0)
        stepsBefore += static_cast<double>(framesAtThisTempo) / stepLength;
    framesAtThisTempo = 0;
    stepLength = framesPerStep;
}

void HeldTime::moveOn(int moreFrames)
{
    frames += moreFrames;
    framesAtThisTempo += moreFrames;
}

void HeldTime::setLength(const OscillatorSound& settings)
{
    lengthInSteps.reset();
    lengthInMs.reset();
    const double steps = settings.chosenAmount(Control::lengthSteps);
    const auto ms = static_cast<double>(settings[Control::lengthMs]);
    if (!settings.choice<bool>(Control::lengthSync))
        lengthInMs = isOff(controlInfo(Control::lengthMs), ms) ? std::nullopt : std::optional(ms);
    else if (steps > 0)
        lengthInSteps = steps;
}

std::int64_t HeldTime::framesLeft() const
{
    if (lengthInSteps)
        return fromNow(nearestSample((*lengthInSteps - stepsBefore) * stepLength), framesAtThisTempo);
    return lengthInMs ? fromNow(nextSample(*lengthInMs * sampleRate / 1000), frames) : forever;
}

} // namespace iconsequence
