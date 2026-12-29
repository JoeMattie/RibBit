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
    const int patternSteps = std::max(1, way.patternSteps);
    const int last = goesForwards ? patternSteps - 1 : 0;
    const bool isLast = step.number == last;
    return {.step = step.number,
            .nextStep = isLast ? patternSteps - 1 - last : step.number + (goesForwards ? 1 : -1),
            .goesOn = !isLast,
            .stretch = stretch,
            .shuffle = way.shuffle,
            .ticks = {unitsOf(static_cast<double>(leftEdge) + step.over * ticks),
                      unitsOf((goesForwards ? ticks : -ticks) / step.seconds), unitsOf(1)},
            .direction = way.direction};
}
float waveAt(const Tremolo& tremolo, double share, double wavesPerSecond)
{
    constexpr double goesDown = 0.85;
    const TremoloWave wave{.depth = goesDown * tremolo.depth.value() / 100,
                           .shape = tremolo.shape.value() / 100.0,
                           .stereo = tremolo.stereo.value() / 100.0};
    return gainsInWave(wave, share, secondsToBright * wavesPerSecond).left;
}
} // namespace

float neonAt(const Tremolo& tremolo, double share, double wavesPerSecond)
{
    constexpr double wavesForEvery = 3, wavesForSteady = 6;
    if (wavesPerSecond > wavesForSteady)
        return 1;
    if (wavesPerSecond > wavesForEvery) {
        share /= 2;
        wavesPerSecond /= 2;
    }
    return waveAt(tremolo, share, wavesPerSecond);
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
    const auto place = placeOf(step, way, stretch);
    const int patternSteps = std::max(1, way.patternSteps);
    const double ticksPerSecond = std::abs(place.ticks.perFrame());
    const double patternTicks = static_cast<double>(stepStartTick(patternSteps, way.shuffle));
    const double patternSeconds = patternTicks / ticksPerSecond;
    const auto brightRateWith = [&](int times) {
        double wavesPerSecond;
        double brightStarts;
        if (tremolo.sync) {
            const int waveSteps = std::max(1, static_cast<int>(tremolo.steps.value())) * times;
            const double waveTicks = std::max(1.0, static_cast<double>(stepStartTick(waveSteps, way.shuffle)));
            wavesPerSecond = ticksPerSecond / waveTicks;
            brightStarts = std::ceil(static_cast<double>(patternSteps) / waveSteps);
        } else {
            const double waveSeconds = 10.0 / tremolo.speed.value() * times;
            wavesPerSecond = 1.0 / waveSeconds;
            brightStarts = std::ceil(patternSeconds / waveSeconds);
        }
        return std::max(wavesPerSecond, brightStarts / patternSeconds);
    };
    constexpr double mostWaves = 3;
    const int times = brightRateWith(1) <= mostWaves ? 1 : brightRateWith(2) <= mostWaves ? 2 : 0;
    if (times == 0) {
        waves.startAfresh();
        return 1;
    }
    waves.follow({.sync = tremolo.sync,
                  .steps = static_cast<int>(tremolo.steps.value()) * times,
                  .frames = 10.0 / tremolo.speed.value() * times});
    waves.beginBlock(place);
    const auto at = waves.at(place, 0);
    const auto lightOf = [&](const RoundsInSong::Moment& moment) {
        const double share = goesForwards ? moment.share : -moment.share; // Bright from the beat on, as it is loud.
        return waveAt(tremolo, share, ticksPerSecond / moment.ticks);
    };
    const float here = lightOf(at.now);
    return at.next ? std::lerp(here, lightOf(*at.next), static_cast<float>(at.over)) : here;
}

} // namespace iconsequence::mixer
