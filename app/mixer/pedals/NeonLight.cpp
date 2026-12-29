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
PlaceInPattern placeOf(const LineMotion::Step& step, const NeonLight::Way& way, std::uint32_t stretch)
{
    constexpr double unitsPerTick = 1000000;
    const auto leftEdge = stepStartTick(step.number, way.shuffle);
    const auto ticks = static_cast<double>(stepStartTick(step.number + 1, way.shuffle) - leftEdge);
    const auto unitsOf = [](double all) { return std::llround(all * unitsPerTick); };
    const bool goesForwards = way.direction == PlayDirection::forwards;
    const int last = goesForwards ? stepCount - 1 : 0;
    const bool isLast = step.number == last;
    return {.step = step.number,
            .nextStep = isLast ? stepCount - 1 - last : step.number + (goesForwards ? 1 : -1),
            .goesOn = !isLast,
            .stretch = stretch,
            .shuffle = way.shuffle,
            .ticks = {unitsOf(static_cast<double>(leftEdge) + step.over * ticks),
                      unitsOf((goesForwards ? ticks : -ticks) / step.seconds), unitsOf(1)},
            .direction = way.direction};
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

float NeonLight::next(const Tremolo& tremolo, const Way& way, const std::optional<LineMotion::Step>& step,
                      Clock::time_point now)
{
    const bool isKnown = step && step->seconds > 0;
    if (!isKnown)
        waves.startAfresh();
    const float wanted = isKnown ? lightIn(tremolo, way, *step) : 1;
    const auto before = std::exchange(lastPicture, now);
    // After Play, a jump or a turn of a slider, it can be anywhere in the wave.
    const auto most = before ? std::chrono::duration<double>(now - *before).count() / secondsToBright : 1;
    return light += static_cast<float>(std::clamp(static_cast<double>(wanted - light), -most, most));
}

float NeonLight::lightIn(const Tremolo& tremolo, const Way& way, const LineMotion::Step& step)
{
    const bool goesForwards = way.direction == PlayDirection::forwards;
    const int before = std::exchange(lastStep, step.number);
    if (goesForwards ? step.number < before : step.number > before)
        ++stretch;
    waves.follow({.sync = tremolo.sync, .steps = tremolo.steps.value(), .frames = 10.0 / tremolo.speed.value()});
    const auto place = placeOf(step, way, stretch);
    waves.beginBlock(place);
    const auto at = waves.at(place, 0);
    const auto lightOf = [&](const RoundsInSong::Moment& moment) {
        const double share = goesForwards ? moment.share : -moment.share; // Bright from the beat on, as it is loud.
        return neonAt(tremolo, share, place.ticks.perFrame() / moment.ticks);
    };
    const float here = lightOf(at.now);
    return at.next ? std::lerp(here, lightOf(*at.next), static_cast<float>(at.over)) : here;
}

} // namespace iconsequence::mixer
