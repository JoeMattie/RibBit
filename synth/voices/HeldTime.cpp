#include "synth/voices/HeldTime.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

/// The first sample that begins at or after the end. So a glide note right at the end still finds the voice held,
/// however the grid has rounded the starts of the two notes.
std::int64_t framesUntil(double end, std::int64_t now)
{
    constexpr double roundingError = 1e-6;
    return std::max(std::int64_t{0}, static_cast<std::int64_t>(std::ceil(end - roundingError)) - now);
}

} // namespace

void HeldTime::start()
{
    frames = framesAtThisTempo = 0;
    stepsBefore = 0;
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

std::int64_t HeldTime::framesLeft(const InstrumentSound& settings) const
{
    if (settings.choice<bool>(Control::lengthSync)) {
        const double steps = settings.chosenAmount(Control::lengthSteps);
        return steps > 0 ? framesUntil((steps - stepsBefore) * stepLength, framesAtThisTempo) : forever;
    }
    const auto ms = static_cast<double>(settings[Control::lengthMs]);
    return isOff(controlInfo(Control::lengthMs), ms) ? forever : framesUntil(ms * sampleRate / 1000, frames);
}

} // namespace iconsequence
