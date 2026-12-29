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
constexpr float loudestSound = 1e12f; // No sound gets there, also not through several compressors with all their Gain.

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

// Each filter takes a whole part of the stretch before the next one begins, and all of them work with copies. So the
// compiler knows that no result changes the next value to read. Only then does it take several lanes at once.

void Tubes::letThrough(Stretch& stretch, std::span<const TubeKnobs> knobs, const TubeRates& rates)
{
    std::array<Lanes, mostFrames> heard;
    std::array<Lanes, 2 * mostFrames> twice;
    std::array<Lanes, 4 * mostFrames> fourTimes;
    for (std::size_t done = 0; done < knobs.size();) {
        const Part part = listen(stretch, heard, done, knobs.size(), rates.framesOfRest);
        done += part.frames;
        const std::span<Lanes> in = std::span(heard).subspan(part.start, part.frames);
        const std::span<const Lanes> amounts = std::span(stretch.amounts).subspan(part.start, part.frames);
        const std::span<const TubeKnobs> knobsNow = knobs.subspan(part.start, part.frames);
        const std::span<Lanes> atTwo = std::span(twice).first(2 * part.frames);
        const std::span<Lanes> atFour = std::span(fourTimes).first(4 * part.frames);

        std::array<Lanes, mostFrames> through;
        upToTwo.goUp(in, atTwo);
        if (rates.isFourTimes) {
            upToFour.goUp(atTwo, atFour);
            glow(atFour, amounts, knobsNow, rates);
            downToTwo.goDown(atFour, atTwo);
        } else {
            glow(atTwo, amounts, knobsNow, rates);
        }
        downToOne.goDown(atTwo, std::span(through).first(part.frames));

        Lanes sounds; // 0 for a lane that rests.
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            sounds[lane] = quietFrames[lane] < rates.framesOfRest ? 1.0f : 0.0f;
        for (std::size_t frame = 0; frame < part.frames; ++frame) {
            const Lanes before = stretch.sounds[part.start + frame];
            const Lanes inside = stretch.inside[part.start + frame];
            const Lanes clean = in[frame];
            const Lanes dirty = through[frame];
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                const float mixed = clean[lane] + inside[lane] * (sounds[lane] * dirty[lane] - clean[lane]);
                result[lane] = inside[lane] != 0 ? mixed : before[lane];
            }
            stretch.sounds[part.start + frame] = result;
        }
    }
}

/// Works out what goes in here, up to the next frame in which a lane starts anew. That happens when it has been quiet
/// for long enough, and at the first sound after that. It also counts as quiet when nothing of it is inside any more.
Tubes::Part Tubes::listen(
    const Stretch& stretch, std::span<Lanes> heard, std::size_t start, std::size_t end, int framesOfRest)
{
    for (std::size_t frame = start; frame < end; ++frame) {
        const Counts before = quietFrames;
        const Lanes sound = stretch.sounds[frame];
        const Lanes inside = stretch.inside[frame];
        Counts now;
        Lanes in;
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            // A broken sample, also one that is not a number, would stay in the filters for good.
            const float fine = std::abs(sound[lane]) < loudestSound ? sound[lane] : 0.0f;
            in[lane] = inside[lane] != 0 ? fine : 0.0f;
            const std::int32_t waited = std::min(before[lane] + 1, longEnough);
            const std::int32_t quiet = inside[lane] != 0 ? waited : std::max(waited, framesOfRest);
            now[lane] = in[lane] != 0 ? 0 : quiet;
        }
        std::int32_t changes = 0; // Below 0 as soon as a lane begins or ends its rest.
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            changes |= (before[lane] - framesOfRest) ^ (now[lane] - framesOfRest);
        if (changes < 0) {
            if (frame > start)
                return {start, frame - start};
            for (std::size_t lane = 0; lane < laneCount; ++lane)
                if ((before[lane] < framesOfRest) != (now[lane] < framesOfRest))
                    forget(lane);
        }
        quietFrames = now;
        heard[frame] = in;
    }
    return {start, end - start};
}

void Tubes::forget(std::size_t lane)
{
    upToTwo.forget(lane);
    upToFour.forget(lane);
    downToTwo.forget(lane);
    downToOne.forget(lane);
    for (Lanes* each : {&state.low, &state.first.rounded, &state.coupled, &state.second.rounded, &state.bright,
             &state.direct})
        (*each)[lane] = 0;
    warmFor.reset();
}

/// The knobs can stand elsewhere than a frame ago, and the average has to begin where the sound was with those of now.
void Tubes::warmUp(State& state, TubeKnobs knobs)
{
    const auto warm = [](Tube& tube, float gain, float bias) {
        const Lanes rounded = tube.rounded;
        Lanes bent;
        Lanes root;
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            bent[lane] = gain * rounded[lane] + bias;
            root[lane] = std::sqrt(1 + bent[lane] * bent[lane]);
        }
        tube.bent = bent;
        tube.root = root;
    };
    warm(state.first, knobs.firstGain, knobs.firstBias);
    warm(state.second, knobs.secondGain, secondBias);
}

/// There are two or four moments for each of the knobs and amounts.
void Tubes::glow(std::span<Lanes> moments, std::span<const Lanes> amounts, std::span<const TubeKnobs> knobs,
    const TubeRates& rates)
{
    // The average of x / sqrt(1 + x * x) between two values is their sum, divided by the sum of the two roots.
    const auto bend = [](Tube& tube, std::size_t lane, float value) {
        const float root = std::sqrt(1 + value * value);
        const float average = (tube.bent[lane] + value) / (tube.root[lane] + root);
        tube.bent[lane] = value;
        tube.root[lane] = root;
        return average;
    };
    State now = state;
    const TubeRates steps = rates;
    const std::size_t inFrame = rates.isFourTimes ? 4 : 2;
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const TubeKnobs all = knobs[frame];
        const Lanes amount = amounts[frame];
        if (warmFor != all) {
            warmUp(now, all);
            warmFor = all;
        }
        for (Lanes& moment : moments.subspan(inFrame * frame, inFrame)) {
            const Lanes sound = moment;
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                now.low[lane] += steps.lowStep * (sound[lane] - now.low[lane]);
                const float thinned = sound[lane] - thinning * now.low[lane];
                now.first.rounded[lane] += steps.roundStep * (thinned - now.first.rounded[lane]);
                const float warm
                    = bend(now.first, lane, all.firstGain * now.first.rounded[lane] + all.firstBias) - all.firstRest;

                now.coupled[lane] += steps.coupleStep * (warm - now.coupled[lane]);
                now.second.rounded[lane]
                    += steps.roundStep * (warm - now.coupled[lane] - now.second.rounded[lane]);
                const float square
                    = bend(now.second, lane, all.secondGain * now.second.rounded[lane] + secondBias) - steps.secondRest;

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
    return std::ranges::all_of(quietFrames, [&](std::int32_t quiet) { return quiet >= rates.framesOfRest; });
}

} // namespace iconsequence
