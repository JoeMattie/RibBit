#include "synth/mix/Fuzzes.h"

#include "synth/mix/HardCorner.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

// In hertz.
constexpr double thinnedBelow = 600; // Less of this goes into the corners.
constexpr double roundedAbove = 9000;
constexpr double letOutAbove = 10; // Every note, but no direct current.
constexpr double darkestTone = 1500;
constexpr double brightestTone = 20000;
constexpr double heardMoreAbove = 1700;

constexpr float thinning = 0.93f;
constexpr float leastGain = 3;
constexpr float mostGain = 50;
constexpr float farthest = 1000; // Anything beyond is cut off just the same, and its third power would be no number.

// The gap is wider on one side, or only every other harmonic would come out.
constexpr float widestAbove = 0.62f;
constexpr float widestBelow = 0.28f;
constexpr double secondsToGetLouder = 0.002;
constexpr double secondsToGetQuieter = 0.12; // The gap stays wide for a moment when a note dies away.

// With a longer one, a quiet note right after a loud one starts too loud. A shorter one moves within each wave of a
// deep note, and changes how it sounds.
constexpr double secondsOfLoudness = 0.015;
constexpr float highsCount = 0.58f; // So much more than the rest, which makes 4 dB.
constexpr float faintest = 1e-9f;   // Of the power of 0 dB. Below it, nothing is evened out.
constexpr double restSeconds = 0.2;

float gainOf(float decibels)
{
    constexpr float octavesPerDecibel = 0.16609640f;
    return std::exp2(octavesPerDecibel * decibels);
}

/// The clean sound fades over into the corners up to here.
float dirtAt(float drive)
{
    constexpr float allDirt = 0.4f;
    const float way = std::min(drive / allDirt, 1.0f);
    return way * way * (3 - 2 * way);
}

float atMost(float value, float most)
{
    return value < most ? value : most;
}

/// One lane of a filter as in EqBandFilter, for a band that is a bell.
float ring(float sound, float& first, float& second, const EqCoefficients& bell, float open, float opened)
{
    const float driven = sound - second;
    const float band = open * first + opened * driven;
    const float low = second + opened * first + bell.tuning * opened * driven;
    first = 2 * band - first;
    second = 2 * low - second;
    return bell.inputShare * sound + bell.bandShare * band + bell.lowShare * low;
}

} // namespace

FuzzRates::FuzzRates(double sampleRate)
    : momentsInFrame(HigherRate::momentsInFrame(sampleRate))
    , momentsInSecond(static_cast<double>(momentsInFrame) * sampleRate)
    , framesOfRest(static_cast<int>(restSeconds * sampleRate))
    , buzz(designFilter(EqBand::Type::bell, 2800, 10, 0.9, momentsInSecond))
    , hollow(designFilter(EqBand::Type::bell, 500, -8, 0.7, momentsInSecond))
{
    const auto shareOfWay = [](double part) { return static_cast<float>(1 - std::exp(-part)); };
    const double turn = 2 * std::numbers::pi;
    steps = {.thinned = shareOfWay(turn * thinnedBelow / momentsInSecond),
        .rounded = shareOfWay(turn * roundedAbove / momentsInSecond),
        .louder = shareOfWay(1 / (secondsToGetLouder * momentsInSecond)),
        .quieter = shareOfWay(1 / (secondsToGetQuieter * momentsInSecond)),
        .direct = shareOfWay(turn * letOutAbove / momentsInSecond),
        .still = shareOfWay(turn * letOutAbove / sampleRate),
        .dull = shareOfWay(turn * heardMoreAbove / sampleRate),
        .power = shareOfWay(1 / (secondsOfLoudness * sampleRate))};
}

FuzzKnobs FuzzRates::knobsFor(float drive, float fuzz, float tone, float volume) const
{
    drive /= 100;
    const float dirt = dirtAt(drive);
    const float gain = gainOf(volume);
    const double hertz = darkestTone * std::pow(brightestTone / darkestTone, static_cast<double>(tone) / 100);
    return {.clean = gain * (1 - dirt),
        .dirty = gain * dirt,
        .gain = leastGain * std::pow(mostGain / leastGain, drive),
        .gapAbove = widestAbove * fuzz / 100,
        .gapBelow = widestBelow * fuzz / 100,
        .toneStep = static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond))};
}

// Everything works with copies, as in Tubes. So the compiler takes several lanes at once.

void Fuzzes::letThrough(Stretch& stretch, std::span<const FuzzKnobs> knobs, const FuzzRates& rates)
{
    for (std::size_t start = 0; start < knobs.size();) {
        const std::size_t most = knobs.size() - start;
        std::array<Lanes, mostFrames> heard;
        const std::size_t frames = rests.listen(std::span(stretch.sounds).subspan(start, most),
            std::span(stretch.inside).subspan(start, most), heard, rates.framesOfRest,
            [this](std::size_t lane) { forget(lane); });
        const std::span<const Lanes> amounts = std::span(stretch.amounts).subspan(start, frames);
        const std::span<const FuzzKnobs> knobsNow = knobs.subspan(start, frames);
        std::array<Lanes, mostFrames> through;
        higherRate.letThrough(std::span(heard).first(frames), std::span(through).first(frames), rates.momentsInFrame,
            [&](std::span<Lanes> moments) { cut(moments, amounts, knobsNow, rates); });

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

void Fuzzes::forget(std::size_t lane)
{
    higherRate.forget(lane);
    for (Lanes* each : {&state.low, &state.now, &state.before, &state.longBefore, &state.peak, &state.level,
             &state.dull, &state.duller, &state.buzz.first, &state.buzz.second, &state.hollow.first,
             &state.hollow.second, &state.direct, &state.in.still, &state.in.dull, &state.in.power, &state.out.still,
             &state.out.dull, &state.out.power})
        (*each)[lane] = 0;
}

/// There are several moments for each of the knobs and amounts.
void Fuzzes::cut(std::span<Lanes> moments, std::span<const Lanes> amounts, std::span<const FuzzKnobs> knobs,
    const FuzzRates& rates)
{
    State now = state;
    const FuzzRates::Steps steps = rates.steps;
    const EqCoefficients buzz = rates.buzz;
    const EqCoefficients hollow = rates.hollow;
    const float buzzOpen = 1 / (1 + buzz.tuning * (buzz.tuning + buzz.damping));
    const float hollowOpen = 1 / (1 + hollow.tuning * (hollow.tuning + hollow.damping));
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const FuzzKnobs all = knobs[frame];
        const Lanes amount = amounts[frame];
        const float faintestOut = faintest * all.gain * all.gain;
        Lanes even; // What makes the cut sound as loud as the one that came in.
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            even[lane] = std::sqrt((now.in.power[lane] + faintest) / (now.out.power[lane] + faintestOut));

        Lanes in{};
        Lanes out{};
        for (Lanes& moment : moments.subspan(rates.momentsInFrame * frame, rates.momentsInFrame)) {
            const Lanes sound = moment;
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                now.low[lane] += steps.thinned * (sound[lane] - now.low[lane]);
                const float thinned = sound[lane] - thinning * now.low[lane];
                now.longBefore[lane] = now.before[lane];
                now.before[lane] = now.now[lane];
                now.now[lane] += steps.rounded * (thinned - now.now[lane]);

                const float height = std::abs(now.now[lane]);
                now.peak[lane] += (height > now.peak[lane] ? steps.louder : steps.quieter) * (height - now.peak[lane]);
                now.level[lane] += steps.louder * (now.peak[lane] - now.level[lane]);
                const float level = atMost(all.gain * now.level[lane], farthest);
                const auto pushed = [&](float value) {
                    const float far = all.gain * value;
                    return far < -farthest ? -farthest : atMost(far, farthest);
                };
                const float square = HardCorner::of(pushed(now.now[lane]), pushed(now.before[lane]),
                    pushed(now.longBefore[lane]), all.gapAbove * level, all.gapBelow * level);

                now.dull[lane] += all.toneStep * (square - now.dull[lane]);
                now.duller[lane] += all.toneStep * (now.dull[lane] - now.duller[lane]);
                const float buzzing = ring(now.duller[lane], now.buzz.first[lane], now.buzz.second[lane], buzz,
                    buzzOpen, buzz.tuning * buzzOpen);
                const float voiced = ring(buzzing, now.hollow.first[lane], now.hollow.second[lane], hollow, hollowOpen,
                    hollow.tuning * hollowOpen);
                out[lane] = voiced;

                // Direct current goes out last, because the evening moves a little within each wave and makes some.
                const float evened = even[lane] * voiced;
                now.direct[lane] += steps.direct * (evened - now.direct[lane]);
                const float through = all.clean * sound[lane] + all.dirty * (evened - now.direct[lane]);
                result[lane] = sound[lane] + amount[lane] * (through - sound[lane]);
            }
            in = sound;
            moment = result;
        }

        const auto measure = [&](Loudness& loudness, const Lanes& sound) {
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                loudness.still[lane] += steps.still * (sound[lane] - loudness.still[lane]);
                const float moving = sound[lane] - loudness.still[lane];
                loudness.dull[lane] += steps.dull * (moving - loudness.dull[lane]);
                const float heard = moving + highsCount * (moving - loudness.dull[lane]);
                loudness.power[lane] += steps.power * (heard * heard - loudness.power[lane]);
            }
        };
        measure(now.in, in);
        measure(now.out, out);
    }
    state = now;
}

bool Fuzzes::isSilent(const FuzzRates& rates) const
{
    return rests.isAllAtRest(rates.framesOfRest);
}

} // namespace iconsequence
