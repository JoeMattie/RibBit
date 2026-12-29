#include "NeonLight.h"
#include "core/model/Pattern.h"
#include "synth/mix/TremoloEffect.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace iconsequence::mixer {

namespace {
constexpr double secondsToBright = 0.08; // From dark, and the same back.

// For the waves, which count in ticks. A second takes the place of a sample here.
PlaceInPattern placeOf(const LineMotion::Step& step, Shuffle shuffle, std::uint32_t stretch)
{
    constexpr double unitsPerTick = 1000000;
    const auto begins = stepStartTick(step.number, shuffle);
    const auto ticks = static_cast<double>(stepStartTick(step.number + 1, shuffle) - begins);
    const auto unitsOf = [](double all) { return std::llround(all * unitsPerTick); };
    const bool isLast = step.number == stepCount - 1;
    return {.step = step.number,
            .nextStep = isLast ? 0 : step.number + 1,
            .goesOn = !isLast,
            .stretch = stretch,
            .shuffle = shuffle,
            .ticks = {unitsOf(static_cast<double>(begins) + step.over * ticks), unitsOf(ticks / step.seconds),
                      unitsOf(1)}};
}
} // namespace

float neonAt(const Tremolo& tremolo, double share, double wavesPerSecond)
{
    constexpr double goesDown = 0.85, swingsFullyUpTo = 3, staysFrom = 6;
    const double swing = std::clamp((staysFrom - wavesPerSecond) / (staysFrom - swingsFullyUpTo), 0.0, 1.0);
    const TremoloWave wave{.depth = goesDown * swing * tremolo.depth.value() / 100,
                           .shape = tremolo.shape.value() / 100.0,
                           .stereo = tremolo.stereo.value() / 100.0};
    return gainsInWave(wave, share, secondsToBright * wavesPerSecond).left;
}

float NeonLight::next(const Tremolo& tremolo, Shuffle shuffle, const std::optional<LineMotion::Step>& step,
                      Clock::time_point now)
{
    const bool isKnown = step && step->seconds > 0;
    if (!isKnown)
        waves.startAfresh();
    const float wanted = isKnown ? lightIn(tremolo, shuffle, *step) : 1;
    const auto before = std::exchange(lastPicture, now);
    // After Play, a jump or a turn of a slider, it can be anywhere in the wave.
    const auto most = before ? std::chrono::duration<double>(now - *before).count() / secondsToBright : 1;
    return light += static_cast<float>(std::clamp(static_cast<double>(wanted - light), -most, most));
}

float NeonLight::lightIn(const Tremolo& tremolo, Shuffle shuffle, const LineMotion::Step& step)
{
    if (std::exchange(lastStep, step.number) > step.number)
        ++stretch;
    waves.follow({.sync = tremolo.sync, .steps = tremolo.steps.value(), .frames = 10.0 / tremolo.speed.value()});
    const auto place = placeOf(step, shuffle, stretch);
    waves.beginBlock(place);
    const auto at = waves.at(place, 0);
    const auto lightOf = [&](const RoundsInSong::Moment& moment) {
        return neonAt(tremolo, moment.share, place.ticks.perFrame() / moment.ticks);
    };
    const float here = lightOf(at.now);
    return at.next ? std::lerp(here, lightOf(*at.next), static_cast<float>(at.over)) : here;
}

} // namespace iconsequence::mixer
