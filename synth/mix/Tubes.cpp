#include "synth/mix/Tubes.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

// In hertz.
constexpr double thinnedBelow = 350; // Less of this goes into the first tube, or low notes would flap.
constexpr double roundedAbove = 5000;
constexpr double coupledAbove = 30;
constexpr double letOutAbove = 10; // Every note, but no direct current.
constexpr double darkestTone = 1000;
constexpr double brightestTone = 20000;

constexpr float thinning = 0.7f;
// The bias of the first tube grows with its gain, or a loud sound would clip on both sides alike. Then nothing of the
// second harmonic would be left with much Drive.
constexpr float leastBias = 0.3f;
constexpr float coldness = 0.13f; // As a share of the level that counts as 0 dB.
constexpr float secondBias = 0.3f;
constexpr double restSeconds = 0.25;
constexpr float loudestSound = 1e12f; // No sound gets there, also not through several compressors with all their Gain.

/// How many decibels louder or quieter the tubes have to be at each tenth of the way of Drive, so that a sound stays as
/// loud as it was. This is the middle of what our own sounds need.
constexpr std::array<float, 11> makeup{7.0f, 3.0f, -0.6f, -3.5f, -5.7f, -7.1f, -7.9f, -8.4f, -8.8f, -9.0f, -9.2f};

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

float restOf(float bias)
{
    return bias / std::sqrt(1 + bias * bias);
}

} // namespace

TubeRates::TubeRates(double sampleRate)
    : isFourTimes(sampleRate < 80000)
    , momentsInSecond((isFourTimes ? 4 : 2) * sampleRate)
    , framesOfRest(static_cast<int>(restSeconds * sampleRate))
{
    const auto stepAt = [this](double hertz) {
        return static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
    };
    lowStep = stepAt(thinnedBelow);
    roundStep = stepAt(roundedAbove);
    coupleStep = stepAt(coupledAbove);
    directStep = stepAt(letOutAbove);
    secondRest = restOf(secondBias);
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
    knobs.firstRest = restOf(knobs.firstBias);
    knobs.secondGain = 1 + 3 * drive;
    knobs.toneStep = static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
    return knobs;
}

void Tubes::next(
    Lanes& sound, const Lanes& inside, const Lanes& amounts, const TubeKnobs& knobs, const TubeRates& rates)
{
    const Lanes heard = listen(sound, inside, rates.framesOfRest);
    warmUp(knobs);
    std::array<Lanes, 2> twice;
    upToTwo.goUp(heard, twice[0], twice[1]);
    for (Lanes& one : twice) {
        if (!rates.isFourTimes) {
            one = glow(one, amounts, knobs, rates);
            continue;
        }
        std::array<Lanes, 2> again;
        upToFour.goUp(one, again[0], again[1]);
        for (Lanes& moment : again)
            moment = glow(moment, amounts, knobs, rates);
        one = downToTwo.goDown(again[0], again[1]);
    }
    const Lanes through = downToOne.goDown(twice[0], twice[1]);
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        const float left = quietFrames[lane] < rates.framesOfRest ? through[lane] : 0.0f;
        const float mixed = heard[lane] + inside[lane] * (left - heard[lane]);
        sound[lane] = inside[lane] == 0 ? sound[lane] : mixed;
    }
}

/// What goes in here. A lane starts anew when it has been quiet for long enough, and when nothing of it is inside any
/// more.
Lanes Tubes::listen(const Lanes& sound, const Lanes& inside, int framesOfRest)
{
    Lanes heard;
    std::array<std::int32_t, laneCount> startsAnew;
    std::int32_t anyStartsAnew = 0;
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        // A broken sample, also one that is not a number, would stay in the filters for good.
        const bool isIn = inside[lane] != 0 && std::abs(sound[lane]) < loudestSound;
        heard[lane] = isIn ? sound[lane] : 0.0f;
        const std::int32_t before = quietFrames[lane];
        const std::int32_t waited = std::min(before + 1, longEnough);
        const std::int32_t quiet = inside[lane] == 0 ? std::max(waited, framesOfRest) : waited;
        const std::int32_t now = heard[lane] != 0 ? 0 : quiet;
        startsAnew[lane] = before < framesOfRest && now >= framesOfRest ? 1 : 0;
        startsAnew[lane] |= before >= framesOfRest && now == 0 ? 1 : 0;
        anyStartsAnew |= startsAnew[lane];
        quietFrames[lane] = now;
    }
    if (anyStartsAnew != 0)
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            if (startsAnew[lane] != 0)
                forget(lane);
    return heard;
}

void Tubes::forget(std::size_t lane)
{
    upToTwo.forget(lane);
    upToFour.forget(lane);
    downToTwo.forget(lane);
    downToOne.forget(lane);
    for (Lanes* state : {&low, &first.rounded, &coupled, &second.rounded, &bright, &direct})
        (*state)[lane] = 0;
}

/// The knobs can stand elsewhere than a frame ago, and the average has to begin where the sound was with those of now.
void Tubes::warmUp(const TubeKnobs& knobs)
{
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        const float one = knobs.firstGain * first.rounded[lane] + knobs.firstBias;
        first.bent[lane] = one;
        first.root[lane] = std::sqrt(1 + one * one);
        const float other = knobs.secondGain * second.rounded[lane] + secondBias;
        second.bent[lane] = other;
        second.root[lane] = std::sqrt(1 + other * other);
    }
}

/// One moment. It gets copies, so that the compiler knows that none of them can change another, and takes several lanes
/// at once.
Lanes Tubes::glow(Lanes sound, const Lanes amounts, const TubeKnobs knobs, const TubeRates rates)
{
    // The average of x / sqrt(1 + x * x) between two values is their sum, divided by the sum of the two roots.
    const auto bend = [](Tube& tube, std::size_t lane, float value) {
        const float root = std::sqrt(1 + value * value);
        const float average = (tube.bent[lane] + value) / (tube.root[lane] + root);
        tube.bent[lane] = value;
        tube.root[lane] = root;
        return average;
    };
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        low[lane] += rates.lowStep * (sound[lane] - low[lane]);
        const float thinned = sound[lane] - thinning * low[lane];
        first.rounded[lane] += rates.roundStep * (thinned - first.rounded[lane]);
        const float warm
            = bend(first, lane, knobs.firstGain * first.rounded[lane] + knobs.firstBias) - knobs.firstRest;

        coupled[lane] += rates.coupleStep * (warm - coupled[lane]);
        second.rounded[lane] += rates.roundStep * (warm - coupled[lane] - second.rounded[lane]);
        const float square
            = bend(second, lane, knobs.secondGain * second.rounded[lane] + secondBias) - rates.secondRest;

        bright[lane] += knobs.toneStep * (square - bright[lane]);
        direct[lane] += rates.directStep * (bright[lane] - direct[lane]);
        const float through = knobs.clean * sound[lane] + knobs.dirty * (bright[lane] - direct[lane]);
        sound[lane] += amounts[lane] * (through - sound[lane]);
    }
    return sound;
}

bool Tubes::isSilent(const TubeRates& rates) const
{
    return std::ranges::all_of(quietFrames, [&](std::int32_t quiet) { return quiet >= rates.framesOfRest; });
}

} // namespace iconsequence
