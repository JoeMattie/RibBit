#include "synth/mix/Tubes.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

// In hertz.
constexpr double thinnedBelow = 350; // Less of this goes into the first tube, or low notes would flap.
constexpr double roundedAbove = 8000;
constexpr double coupledAbove = 30;
constexpr double letOutAbove = 10; // Every note, but no direct current.
constexpr double darkestTone = 1500;
constexpr double brightestTone = 20000;

constexpr float thinning = 0.7f;
// The bias of the first tube grows with its gain, or a loud sound would clip on both sides alike. Then nothing of the
// second harmonic would be left with much Drive. With more of it, a quiet sound would no longer get out of the cold
// part of the tube, and the more Drive, the quieter it would be.
constexpr float leastBias = 0.3f;
constexpr float coldness = 0.1f; // As a share of the level that counts as 0 dB.
constexpr float secondBias = 0.3f;
constexpr double restSeconds = 0.2;

/// How many decibels louder or quieter the tubes have to be at each tenth of the way of Drive, so that a sound stays as
/// loud as it was. This is the middle of what our own sounds need with the fader of their track at 60%, and from the
/// half of the way on 0.3 dB more, because a loud lead loses the most there.
constexpr std::array<float, 11> makeup{5.2f, 1.2f, -2.7f, -5.3f, -7.1f, -8.1f, -8.8f, -9.3f, -9.7f, -9.9f, -10.1f};

float gainOf(float decibels)
{
    constexpr float octavesPerDecibel = 0.16609640f;
    return std::exp2(octavesPerDecibel * decibels);
}

float makeupAt(float drive)
{
    const float place = drive * static_cast<float>(makeup.size() - 1);
    const auto before = std::min(static_cast<std::size_t>(place), makeup.size() - 2);
    return std::lerp(makeup[before], makeup[before + 1], place - static_cast<float>(before));
}

/// The clean sound fades over into the tubes up to here.
float dirtAt(float drive)
{
    constexpr float allDirt = 0.5f;
    const float way = std::min(drive / allDirt, 1.0f);
    return way * way * (3 - 2 * way);
}

} // namespace

TubeRates::TubeRates(double sampleRate)
    : momentsInFrame(HigherRate::momentsInFrame(sampleRate))
    , momentsInSecond(static_cast<double>(momentsInFrame) * sampleRate)
    , framesOfRest(static_cast<int>(restSeconds * sampleRate))
{
    const auto stepAt = [this](double hertz) {
        return static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
    };
    lowStep = stepAt(thinnedBelow);
    roundStep = stepAt(roundedAbove);
    coupleStep = stepAt(coupledAbove);
    directStep = stepAt(letOutAbove);
    secondRest = SoftBend::of(secondBias);
}

TubeKnobs TubeRates::knobsFor(float drive, float tone, float volume) const
{
    drive /= 100;
    const float dirt = dirtAt(drive);
    const float gain = gainOf(volume);
    const double hertz = darkestTone * std::pow(brightestTone / darkestTone, static_cast<double>(tone) / 100);
    TubeKnobs knobs;
    knobs.clean = gain * (1 - dirt);
    knobs.dirty = gain * dirt * gainOf(makeupAt(drive));
    knobs.firstGain = 1.5f * std::pow(20.0f, drive);
    knobs.firstBias = leastBias + coldness * knobs.firstGain;
    knobs.firstRest = SoftBend::of(knobs.firstBias);
    knobs.secondGain = 1 + 3 * drive;
    knobs.toneStep = static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
    return knobs;
}

// Each filter takes a whole part of the stretch before the next one begins, and all of them work with copies. So the
// compiler knows that no result changes the next value to read. Only then does it take several lanes at once.

void Tubes::letThrough(Stretch& stretch, std::span<const TubeKnobs> knobs, const TubeRates& rates)
{
    for (std::size_t start = 0; start < knobs.size();) {
        const std::size_t most = knobs.size() - start;
        std::array<Lanes, mostFrames> heard;
        const std::size_t frames = rests.listen(std::span(stretch.sounds).subspan(start, most),
            std::span(stretch.inside).subspan(start, most), heard, rates.framesOfRest,
            [this](std::size_t lane) { forget(lane); });
        const std::span<const Lanes> amounts = std::span(stretch.amounts).subspan(start, frames);
        const std::span<const TubeKnobs> knobsNow = knobs.subspan(start, frames);
        std::array<Lanes, mostFrames> through;
        higherRate.letThrough(std::span(heard).first(frames), std::span(through).first(frames), rates.momentsInFrame,
            [&](std::span<Lanes> moments) { glow(moments, amounts, knobsNow, rates); });

        const Lanes awake = rests.awake(rates.framesOfRest);
        for (std::size_t frame = 0; frame < frames; ++frame) {
            const Lanes before = stretch.sounds[start + frame];
            const Lanes inside = stretch.inside[start + frame];
            const Lanes clean = heard[frame];
            const Lanes dirty = through[frame];
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                const float mixed = clean[lane] + inside[lane] * (awake[lane] * dirty[lane] - clean[lane]);
                result[lane] = inside[lane] != 0 ? mixed : before[lane];
            }
            stretch.sounds[start + frame] = result;
        }
        start += frames;
    }
}

void Tubes::forget(std::size_t lane)
{
    higherRate.forget(lane);
    for (Lanes* each : {&state.low, &state.first.rounded, &state.coupled, &state.second.rounded, &state.bright,
             &state.direct})
        (*each)[lane] = 0;
    warmFor.reset();
}

/// The knobs can stand elsewhere than a frame ago, and the average has to begin where the sound was with those of now.
void Tubes::warmUp(State& state, TubeKnobs knobs)
{
    const auto warm = [](Tube& tube, float gain, float bias) {
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            tube.bend.startAt(lane, gain * tube.rounded[lane] + bias);
    };
    warm(state.first, knobs.firstGain, knobs.firstBias);
    warm(state.second, knobs.secondGain, secondBias);
}

/// There are several moments for each of the knobs and amounts.
void Tubes::glow(std::span<Lanes> moments, std::span<const Lanes> amounts, std::span<const TubeKnobs> knobs,
    const TubeRates& rates)
{
    State now = state;
    const TubeRates steps = rates;
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const TubeKnobs all = knobs[frame];
        const Lanes amount = amounts[frame];
        if (warmFor != all) {
            warmUp(now, all);
            warmFor = all;
        }
        for (Lanes& moment : moments.subspan(rates.momentsInFrame * frame, rates.momentsInFrame)) {
            const Lanes sound = moment;
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                now.low[lane] += steps.lowStep * (sound[lane] - now.low[lane]);
                const float thinned = sound[lane] - thinning * now.low[lane];
                now.first.rounded[lane] += steps.roundStep * (thinned - now.first.rounded[lane]);
                const float intoFirst = all.firstGain * now.first.rounded[lane] + all.firstBias;
                const float warm = now.first.bend.next(lane, intoFirst) - all.firstRest;

                now.coupled[lane] += steps.coupleStep * (warm - now.coupled[lane]);
                now.second.rounded[lane]
                    += steps.roundStep * (warm - now.coupled[lane] - now.second.rounded[lane]);
                const float intoSecond = all.secondGain * now.second.rounded[lane] + secondBias;
                const float square = now.second.bend.next(lane, intoSecond) - steps.secondRest;

                now.bright[lane] += all.toneStep * (square - now.bright[lane]);
                now.direct[lane] += steps.directStep * (now.bright[lane] - now.direct[lane]);
                const float through = all.clean * sound[lane] + all.dirty * (now.bright[lane] - now.direct[lane]);
                result[lane] = sound[lane] + amount[lane] * (through - sound[lane]);
            }
            moment = result;
        }
    }
    state = now;
}

bool Tubes::isSilent(const TubeRates& rates) const
{
    return rests.isAllAtRest(rates.framesOfRest);
}

} // namespace iconsequence
