#include "synth/mix/Fuzzes.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

// In hertz.
constexpr double thinnedBelow = 100; // A little less of this goes in, or a low note would drown its own overtones.
constexpr double tornThinnedBelow = 500;
constexpr double softenedAbove = 5000;
constexpr double firstRoundedAbove = 2000;
constexpr double secondRoundedAbove = 2500;
constexpr double darkBelow = 280;
constexpr double brightAbove = 2200;
constexpr double letOutAbove = 10; // Every note, but no direct current.
constexpr double heardMoreAbove = 1700;
constexpr double octavePreHighHz = 160;  // Coupling high-pass so saw and square waves produce strong upper octaves.
constexpr double octavePreLowHz = 1800;  // Band-limits the octave rectifier so chords and high notes stay clean.
constexpr double octaveDcHz = 35;

constexpr float thinning = 0.4f;
constexpr float tornThinning = 0.9f; // Without its low end, a wave has the peaks that the gap leaves over.
constexpr float leastGain = 2;
constexpr float mostGain = 30;
constexpr float tornGain = 10; // So much on top, or a quiet sound would find no gap.
constexpr float secondGain = 8;
constexpr float darkInBright = 0.5f; // Some low end stays with all of Tone.
constexpr float mostBright = 3;
constexpr float octaveMakeup = 2.6f; // Matches the RMS of DC-blocked full-wave rectified audio to the input.

// Fixed dying-battery bias gap and passive rail sag for Starve.
constexpr float maxStarveGap = 0.13f;
constexpr float starveAboveScale = 1.15f;
constexpr float starveBelowScale = 0.80f;
constexpr float starveSagDepth = 2.2f;
constexpr float starveSenseGain = 900.0f;
constexpr float starveEngageSlope = 10.0f;
constexpr float starveOutFloor = 0.08f;
constexpr float starveBrightWeight = 0.35f;
constexpr double secondsToStarveAttack = 0.0002;
constexpr double secondsToStarveHold = 0.018;
constexpr double secondsToStarveSag = 0.018;

// The gap is wider on one side, or only every other harmonic would come out.
constexpr float widestAbove = 0.85f;
constexpr float widestBelow = 0.5f;
constexpr double secondsToGetLouder = 0.002;
constexpr double secondsToGetQuieter = 0.12; // The gap stays wide for a moment when a note dies away.

// With a longer one, a quiet note right after a loud one starts too loud. A shorter one moves within each wave of a
// deep note, and changes how it sounds.
constexpr double secondsOfLoudness = 0.015;
constexpr float highsCount = 0.58f; // So much more than the rest, which makes 4 dB.
constexpr float faintest = 1e-9f;   // Of the power of 0 dB. Below it, nothing is evened out.
constexpr float leastOut = 0.01f;   // In power, for stages that are fully driven. Every tone comes out louder.
constexpr double restSeconds = 0.2;

// How a note holds.
constexpr float usualLevel = 0.3f; // Of one loud note with its fader at 60%. It stays as loud as it is.
constexpr float mostSoftBelow = 0.15f;
constexpr float leastSoftBelow = 0.007f;
constexpr float holding = 0.8f;                // The rest leaves some difference between a loud note and a quiet one.
constexpr float letsGoBelow = 0.003f * 0.003f; // In power. What is left of a note then goes away soon.

// A note that begins would be taken for a quiet one at first. So a quicker look at it counts by half, which is less
// than the other one as long as the note sounds.
constexpr double secondsOfStart = 0.001;
constexpr float startCounts = 0.5f;

float gainOf(float decibels)
{
    constexpr float octavesPerDecibel = 0.16609640f;
    return std::exp2(octavesPerDecibel * decibels);
}

/// The clean sound fades over into the stages up to here.
float dirtAt(float drive)
{
    constexpr float allDirt = 0.4f;
    const float way = std::min(drive / allDirt, 1.0f);
    return way * way * (3 - 2 * way);
}

/// Branchless first-order antiderivative average of |z| over [prev, cur], vectorizable across lanes.
float adaaAbs(float prev, float cur)
{
    const float absPrev = std::abs(prev);
    const float absCur = std::abs(cur);
    const float sum = absPrev + absCur;
    const bool sameSign = (prev >= 0.0f) == (cur >= 0.0f);
    const float denom = (sameSign || sum == 0.0f) ? 1.0f : sum;
    const float cross = 0.5f * (absPrev * absPrev + absCur * absCur) / denom;
    return sameSign ? 0.5f * sum : cross;
}

/// Branchless first-order antiderivative average of max(0, z) over [prev, cur]. Exact 0 when both are <= 0.
float adaaRelu(float prev, float cur)
{
    const bool bothNeg = prev <= 0.0f && cur <= 0.0f;
    const bool bothPos = prev >= 0.0f && cur >= 0.0f;
    const float pos = std::max(std::max(prev, cur), 0.0f);
    const float span = std::abs(cur - prev);
    const float denom = (bothNeg || bothPos) ? 1.0f : span;
    const float straddle = 0.5f * (pos * pos) / denom;
    return bothNeg ? 0.0f : (bothPos ? 0.5f * (prev + cur) : straddle);
}

} // namespace

FuzzRates::FuzzRates(double sampleRate)
    : momentsInFrame(HigherRate::momentsInFrame(sampleRate))
    , momentsInSecond(static_cast<double>(momentsInFrame) * sampleRate)
    , framesOfRest(static_cast<int>(restSeconds * sampleRate))
{
    const auto shareOfWay = [](double part) { return static_cast<float>(1 - std::exp(-part)); };
    const double turnOfMoment = 2 * std::numbers::pi / momentsInSecond;
    const double turnOfFrame = 2 * std::numbers::pi / sampleRate;
    steps = {.softened = shareOfWay(turnOfMoment * softenedAbove),
        .firstRounded = shareOfWay(turnOfMoment * firstRoundedAbove),
        .secondRounded = shareOfWay(turnOfMoment * secondRoundedAbove),
        .louder = shareOfWay(1 / (secondsToGetLouder * momentsInSecond)),
        .quieter = shareOfWay(1 / (secondsToGetQuieter * momentsInSecond)),
        .dark = shareOfWay(turnOfMoment * darkBelow),
        .bright = shareOfWay(turnOfMoment * brightAbove),
        .direct = shareOfWay(turnOfMoment * letOutAbove),
        .octaveHigh = shareOfWay(turnOfMoment * octavePreHighHz),
        .octaveLow = shareOfWay(turnOfMoment * octavePreLowHz),
        .octaveDirect = shareOfWay(turnOfMoment * octaveDcHz),
        .starveAttack = shareOfWay(1 / (secondsToStarveAttack * momentsInSecond)),
        .starveHold = shareOfWay(1 / (secondsToStarveHold * momentsInSecond)),
        .starveSag = shareOfWay(1 / (secondsToStarveSag * momentsInSecond)),
        .still = shareOfWay(turnOfFrame * letOutAbove),
        .dull = shareOfWay(turnOfFrame * heardMoreAbove),
        .power = shareOfWay(1 / (secondsOfLoudness * sampleRate)),
        .sudden = shareOfWay(1 / (secondsOfStart * sampleRate))};
}

FuzzKnobs FuzzRates::knobsFor(float drive, float fuzz, float tone, float volume, float octave, float starve) const
{
    drive /= 100;
    fuzz /= 100;
    tone /= 100;
    octave /= 100;
    starve /= 100;
    const float dirt = dirtAt(drive);
    const float gain = gainOf(volume);
    const float torn = fuzz * (2 - fuzz); // The first half of the way already does the most.
    const double thinned = thinnedBelow * std::pow(tornThinnedBelow / thinnedBelow, static_cast<double>(torn));
    return {.clean = gain * (1 - dirt),
        .dirty = gain * dirt,
        .firstGain = leastGain * std::pow(mostGain / leastGain, drive) + tornGain * torn,
        .softBelow = mostSoftBelow * std::pow(leastSoftBelow / mostSoftBelow, drive),
        .gapAbove = widestAbove * torn,
        .gapBelow = widestBelow * torn,
        .thinnedStep = static_cast<float>(1 - std::exp(-2 * std::numbers::pi * thinned / momentsInSecond)),
        .thinning = std::lerp(thinning, tornThinning, torn),
        .dark = std::lerp(1.0f, darkInBright, tone),
        .bright = mostBright * tone,
        .octave = octave,
        .starve = starve};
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
            [&](std::span<Lanes> moments) { bendTwice(moments, amounts, knobsNow, rates); });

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
    for (Lanes* each : {&state.low, &state.softened, &state.peak, &state.level, &state.first, &state.both, &state.dark,
             &state.belowBright, &state.direct, &state.in.still, &state.in.dull, &state.in.power, &state.out.still,
             &state.out.dull, &state.out.power, &state.suddenIn, &state.driven, &extras.octaveHigh, &extras.octaveLow,
             &extras.octaveLast, &extras.octaveDirect, &extras.starveLast, &extras.starveHold, &extras.starveSag,
             &extras.starveBias, &extras.stageIn})
        (*each)[lane] = 0;
    for (SoftBend* each : {&state.above, &state.below, &state.second})
        each->startAt(lane, 0);
}

/// What comes out is compared with how far the stages were driven, and not with what went in. Both fall alike in a
/// rest. Otherwise a rest would look like a note that dies away, and the next note would start much too loud.
Lanes Fuzzes::evenedOut(const State& now, const FuzzKnobs& knobs)
{
    Lanes result;
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        const float start = startCounts * now.suddenIn[lane];
        const float power = now.in.power[lane] < start ? start : now.in.power[lane];
        const float level = std::sqrt(power);
        const float held = (usualLevel + knobs.softBelow) / (level + knobs.softBelow);
        const float wanted = level * (1 + holding * (held - 1) * power / (power + letsGoBelow));
        const float driven = now.driven[lane];
        result[lane] = wanted * std::sqrt(driven / (now.out.power[lane] + leastOut * driven + faintest));
    }
    return result;
}

/// Like evenedOut, but prevents auto-makeup from boosting choked or sputtering output when Starve is active.
Lanes Fuzzes::evenedOutWithStarve(const State& now, const FuzzKnobs& knobs)
{
    if (knobs.starve == 0)
        return evenedOut(now, knobs);
    const float toneFloor = starveOutFloor * (knobs.dark * knobs.dark + starveBrightWeight * knobs.bright * knobs.bright);
    const float minOut = std::lerp(leastOut, toneFloor, knobs.starve);
    Lanes result;
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        const float start = startCounts * now.suddenIn[lane];
        const float power = now.in.power[lane] < start ? start : now.in.power[lane];
        const float level = std::sqrt(power);
        const float held = (usualLevel + knobs.softBelow) / (level + knobs.softBelow);
        const float wanted = level * (1 + holding * (held - 1) * power / (power + letsGoBelow));
        const float driven = now.driven[lane];
        const float outPower = std::max(now.out.power[lane] + leastOut * driven, minOut * driven);
        result[lane] = wanted * std::sqrt(driven / (outPower + faintest));
    }
    return result;
}

/// There are several moments for each of the knobs and amounts.
void Fuzzes::bendTwice(std::span<Lanes> moments, std::span<const Lanes> amounts, std::span<const FuzzKnobs> knobs,
    const FuzzRates& rates)
{
    const bool usesExtras = extras.hadExtras
        || std::ranges::any_of(knobs, [](const FuzzKnobs& each) { return each.octave != 0 || each.starve != 0; });
    if (usesExtras) {
        bendTwiceWithExtras(moments, amounts, knobs, rates);
        return;
    }
    State now = state;
    const FuzzRates::Steps steps = rates.steps;
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const FuzzKnobs all = knobs[frame];
        const Lanes amount = amounts[frame];
        const Lanes even = evenedOut(now, all);
        Lanes gapAbove;
        Lanes gapBelow;
        Lanes rest; // What the two halves say in silence.
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            gapAbove[lane] = all.firstGain * all.gapAbove * now.level[lane];
            gapBelow[lane] = all.firstGain * all.gapBelow * now.level[lane];
            rest[lane] = SoftBend::of(gapBelow[lane]) - SoftBend::of(gapAbove[lane]);
            // The gap has moved since the last frame, and that alone must not sound.
            now.above.startAt(lane, all.firstGain * now.softened[lane] - gapAbove[lane]);
            now.below.startAt(lane, all.firstGain * now.softened[lane] + gapBelow[lane]);
        }

        Lanes in{};
        Lanes out{};
        for (Lanes& moment : moments.subspan(rates.momentsInFrame * frame, rates.momentsInFrame)) {
            const Lanes sound = moment;
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                now.low[lane] += all.thinnedStep * (sound[lane] - now.low[lane]);
                const float thinned = sound[lane] - all.thinning * now.low[lane];
                now.softened[lane] += steps.softened * (thinned - now.softened[lane]);
                const float height = std::abs(now.softened[lane]);
                now.peak[lane] += (height > now.peak[lane] ? steps.louder : steps.quieter) * (height - now.peak[lane]);
                now.level[lane] += steps.louder * (now.peak[lane] - now.level[lane]);

                const float intoFirst = all.firstGain * now.softened[lane];
                const float halves = now.above.next(lane, intoFirst - gapAbove[lane])
                    + now.below.next(lane, intoFirst + gapBelow[lane]);
                now.first[lane] += steps.firstRounded * (0.5f * (halves - rest[lane]) - now.first[lane]);
                const float bentTwice = now.second.next(lane, secondGain * now.first[lane]);
                now.both[lane] += steps.secondRounded * (bentTwice - now.both[lane]);

                now.dark[lane] += steps.dark * (now.both[lane] - now.dark[lane]);
                now.belowBright[lane] += steps.bright * (now.both[lane] - now.belowBright[lane]);
                const float voiced
                    = all.dark * now.dark[lane] + all.bright * (now.both[lane] - now.belowBright[lane]);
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
            Lanes power;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                loudness.still[lane] += steps.still * (sound[lane] - loudness.still[lane]);
                const float moving = sound[lane] - loudness.still[lane];
                loudness.dull[lane] += steps.dull * (moving - loudness.dull[lane]);
                const float heard = moving + highsCount * (moving - loudness.dull[lane]);
                power[lane] = heard * heard;
                loudness.power[lane] += steps.power * (power[lane] - loudness.power[lane]);
            }
            return power;
        };
        measure(now.out, out);
        const Lanes powerIn = measure(now.in, in);
        const float gain = all.firstGain * secondGain;
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            now.suddenIn[lane] += steps.sudden * (powerIn[lane] - now.suddenIn[lane]);
            const float reach = gain * gain * now.suddenIn[lane];
            now.driven[lane] += steps.power * (reach / (1 + reach) - now.driven[lane]);
        }
    }
    state = now;
}

void Fuzzes::bendTwiceWithExtras(std::span<Lanes> moments, std::span<const Lanes> amounts,
    std::span<const FuzzKnobs> knobs, const FuzzRates& rates)
{
    State now = state;
    ExtrasState extra = extras;
    if (!extra.hadExtras) {
        extra.octaveHigh = now.softened;
        extra.octaveLow = {};
        extra.octaveLast = {};
        extra.octaveDirect = {};
        extra.starveLast = now.softened;
        extra.starveHold = {};
        extra.starveSag = {};
        extra.starveBias = {};
        extra.stageIn = now.softened;
        extra.hadExtras = true;
    }
    const FuzzRates::Steps steps = rates.steps;
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const FuzzKnobs all = knobs[frame];
        const Lanes amount = amounts[frame];
        const Lanes even = evenedOutWithStarve(now, all);
        Lanes gapAbove;
        Lanes gapBelow;
        Lanes rest;
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            gapAbove[lane] = all.firstGain * all.gapAbove * now.level[lane];
            gapBelow[lane] = all.firstGain * all.gapBelow * now.level[lane];
            rest[lane] = SoftBend::of(gapBelow[lane]) - SoftBend::of(gapAbove[lane]);
            now.above.startAt(lane, all.firstGain * extra.stageIn[lane] - gapAbove[lane]);
            now.below.startAt(lane, all.firstGain * extra.stageIn[lane] + gapBelow[lane]);
        }

        const bool hasOctave = all.octave > 0;
        const bool hasStarve = all.starve > 0;
        const float baseGap = maxStarveGap * all.starve * all.starve;
        const float engageWay = std::min(all.starve * starveEngageSlope, 1.0f);
        const float starveEngage = engageWay * engageWay * (3.0f - 2.0f * engageWay);
        Lanes in{};
        Lanes out{};
        for (Lanes& moment : moments.subspan(rates.momentsInFrame * frame, rates.momentsInFrame)) {
            const Lanes sound = moment;
            Lanes signal;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                now.low[lane] += all.thinnedStep * (sound[lane] - now.low[lane]);
                const float thinned = sound[lane] - all.thinning * now.low[lane];
                now.softened[lane] += steps.softened * (thinned - now.softened[lane]);
                const float height = std::abs(now.softened[lane]);
                now.peak[lane] += (height > now.peak[lane] ? steps.louder : steps.quieter) * (height - now.peak[lane]);
                now.level[lane] += steps.louder * (now.peak[lane] - now.level[lane]);
                signal[lane] = now.softened[lane];
            }

            if (hasOctave) {
                for (std::size_t lane = 0; lane < laneCount; ++lane) {
                    extra.octaveHigh[lane] += steps.octaveHigh * (signal[lane] - extra.octaveHigh[lane]);
                    const float coupled = signal[lane] - extra.octaveHigh[lane];
                    extra.octaveLow[lane] += steps.octaveLow * (coupled - extra.octaveLow[lane]);
                    const float x = extra.octaveLow[lane];
                    const float rect = adaaAbs(extra.octaveLast[lane], x);
                    extra.octaveLast[lane] = x;
                    extra.octaveDirect[lane] += steps.octaveDirect * (rect - extra.octaveDirect[lane]);
                    const float upper = octaveMakeup * (rect - extra.octaveDirect[lane]);
                    signal[lane] += all.octave * (upper - signal[lane]);
                }
            } else {
                extra.octaveHigh = signal;
                extra.octaveLow = {};
                extra.octaveLast = {};
                extra.octaveDirect = {};
            }

            if (hasStarve) {
                for (std::size_t lane = 0; lane < laneCount; ++lane) {
                    const float prev = extra.starveLast[lane];
                    const float cur = signal[lane];
                    extra.starveLast[lane] = cur;
                    const float saggedGap = baseGap * (1.0f + starveSagDepth * extra.starveBias[lane]);
                    const float gapPos = starveAboveScale * saggedGap;
                    const float gapNeg = starveBelowScale * saggedGap;
                    const float rawStarved
                        = adaaRelu(prev - gapPos, cur - gapPos) - adaaRelu(-prev - gapNeg, -cur - gapNeg);
                    const float sensed = starveSenseGain * std::abs(rawStarved);
                    const float conducting = sensed / std::sqrt(1.0f + sensed * sensed);
                    const float holdStep
                        = conducting > extra.starveHold[lane] ? steps.starveAttack : steps.starveHold;
                    extra.starveHold[lane] += holdStep * (conducting - extra.starveHold[lane]);
                    extra.starveSag[lane] += steps.starveSag * (extra.starveHold[lane] - extra.starveSag[lane]);
                    extra.starveBias[lane] += steps.starveSag * (extra.starveSag[lane] - extra.starveBias[lane]);
                    signal[lane] = cur + starveEngage * (rawStarved - cur);
                }
            } else {
                extra.starveLast = signal;
                extra.starveHold = {};
                extra.starveSag = {};
                extra.starveBias = {};
            }
            extra.stageIn = signal;

            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                const float intoFirst = all.firstGain * signal[lane];
                const float halves = now.above.next(lane, intoFirst - gapAbove[lane])
                    + now.below.next(lane, intoFirst + gapBelow[lane]);
                now.first[lane] += steps.firstRounded * (0.5f * (halves - rest[lane]) - now.first[lane]);
                const float bentTwice = now.second.next(lane, secondGain * now.first[lane]);
                now.both[lane] += steps.secondRounded * (bentTwice - now.both[lane]);

                now.dark[lane] += steps.dark * (now.both[lane] - now.dark[lane]);
                now.belowBright[lane] += steps.bright * (now.both[lane] - now.belowBright[lane]);
                const float voiced
                    = all.dark * now.dark[lane] + all.bright * (now.both[lane] - now.belowBright[lane]);
                out[lane] = voiced;

                const float evened = even[lane] * voiced;
                now.direct[lane] += steps.direct * (evened - now.direct[lane]);
                const float through = all.clean * sound[lane] + all.dirty * (evened - now.direct[lane]);
                result[lane] = sound[lane] + amount[lane] * (through - sound[lane]);
            }
            in = sound;
            moment = result;
        }

        const auto measure = [&](Loudness& loudness, const Lanes& sound) {
            Lanes power;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                loudness.still[lane] += steps.still * (sound[lane] - loudness.still[lane]);
                const float moving = sound[lane] - loudness.still[lane];
                loudness.dull[lane] += steps.dull * (moving - loudness.dull[lane]);
                const float heard = moving + highsCount * (moving - loudness.dull[lane]);
                power[lane] = heard * heard;
                loudness.power[lane] += steps.power * (power[lane] - loudness.power[lane]);
            }
            return power;
        };
        measure(now.out, out);
        const Lanes powerIn = measure(now.in, in);
        const float gain = all.firstGain * secondGain;
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            now.suddenIn[lane] += steps.sudden * (powerIn[lane] - now.suddenIn[lane]);
            const float reach = gain * gain * now.suddenIn[lane];
            now.driven[lane] += steps.power * (reach / (1 + reach) - now.driven[lane]);
        }
        extra.hadExtras = hasOctave || hasStarve;
    }
    state = now;
    extras = extra;
}

bool Fuzzes::isSilent(const FuzzRates& rates) const
{
    return rests.isAllAtRest(rates.framesOfRest);
}

} // namespace iconsequence
