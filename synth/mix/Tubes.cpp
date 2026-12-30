#include "synth/mix/Tubes.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

// Tube mode constants (exact values preserved for bit-identical Tube output).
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
constexpr std::array<float, 11> tubeMakeup{5.2f, 1.2f, -2.7f, -5.3f, -7.1f, -8.1f, -8.8f, -9.3f, -9.7f, -9.9f, -10.1f};

// Tape mode constants.
constexpr double tapeSubAbove = 28;
constexpr double tapeBodyBelow = 180;
constexpr double tapeRoundedAbove = 6000;
constexpr double tapeSoftenedAbove = 8500;
constexpr double tapeDarkestTone = 1200;
constexpr double tapeBrightestTone = 18000;
constexpr float tapeBias = 0.08f; // Gentle magnetic asymmetry without turning into Tube's strong 2nd harmonic.
constexpr std::array<float, 11> tapeMakeup{-0.2f, -2.1f, -4.7f, -7.1f, -8.6f, -9.6f, -10.2f, -10.6f, -10.9f, -11.0f, -11.1f};

// Transistor mode constants.
constexpr double transThinnedBelow = 240;
constexpr double transMidHigh = 2200;
constexpr double transMidLow = 700;
constexpr double transRoundedAbove = 8500;
constexpr double transDarkestTone = 1800;
constexpr double transBrightestTone = 20000;
constexpr float transThinning = 0.65f;
constexpr std::array<float, 11> transMakeup{-0.6f, -3.5f, -6.2f, -8.2f, -9.5f, -10.2f, -10.6f, -10.8f, -11.0f, -11.1f, -11.2f};

float makeupAt(const std::array<float, 11>& table, float drive)
{
    const float place = drive * static_cast<float>(table.size() - 1);
    const auto before = std::min(static_cast<std::size_t>(place), table.size() - 2);
    return std::lerp(table[before], table[before + 1], place - static_cast<float>(before));
}

/// The clean sound fades over into the saturator up to here.
float dirtAt(float drive)
{
    constexpr float allDirt = 0.5f;
    const float way = std::min(drive / allDirt, 1.0f);
    return way * way * (3 - 2 * way);
}

} // namespace

float TubeRates::gainOf(float volumeDecibels)
{
    constexpr float octavesPerDecibel = 0.16609640f;
    return std::exp2(octavesPerDecibel * volumeDecibels);
}

TubeRates::TubeRates(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , momentsInFrame(HigherRate::momentsInFrame(sampleRateToUse))
    , momentsInSecond(static_cast<double>(momentsInFrame) * sampleRateToUse)
    , framesOfRest(static_cast<int>(restSeconds * sampleRateToUse))
{
    const auto stepAt = [this](double hertz) {
        return static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
    };
    lowStep = stepAt(thinnedBelow);
    roundStep = stepAt(roundedAbove);
    coupleStep = stepAt(coupledAbove);
    directStep = stepAt(letOutAbove);
    secondRest = SoftBend::of(secondBias);

    tapeSubStep = stepAt(tapeSubAbove);
    tapeBodyStep = stepAt(tapeBodyBelow);
    tapeRoundStep = stepAt(tapeRoundedAbove);
    tapeSoftStep = stepAt(tapeSoftenedAbove);

    transLowStep = stepAt(transThinnedBelow);
    transMidHighStep = stepAt(transMidHigh);
    transMidLowStep = stepAt(transMidLow);
    transRoundStep = stepAt(transRoundedAbove);
}

TubeKnobs TubeRates::knobsFor(TubeDrive::Mode mode, float drive, float tone, float volume) const
{
    drive /= 100;
    const float dirt = dirtAt(drive);
    const float gain = gainOf(volume);
    TubeKnobs knobs;
    knobs.clean = gain * (1 - dirt);

    switch (mode) {
    case TubeDrive::Mode::tape: {
        const double hertz = tapeDarkestTone * std::pow(tapeBrightestTone / tapeDarkestTone, static_cast<double>(tone) / 100);
        knobs.dirty = gain * dirt * gainOf(makeupAt(tapeMakeup, drive));
        knobs.firstGain = 1.15f * std::pow(10.0f, drive);
        knobs.firstBias = tapeBias * (0.4f + 0.6f * drive);
        knobs.firstRest = Tubes::TapeCurve::of(knobs.firstBias);
        knobs.secondGain = 0.25f + 0.45f * drive; // Gentle magnetic HF self-erasure, growing with Drive.
        knobs.toneStep = static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
        knobs.modeAmount = 0.15f + 0.30f * drive; // Warm low-mid body shelf.
        return knobs;
    }
    case TubeDrive::Mode::transistor: {
        const double hertz =
            transDarkestTone * std::pow(transBrightestTone / transDarkestTone, static_cast<double>(tone) / 100);
        knobs.dirty = gain * dirt * gainOf(makeupAt(transMakeup, drive));
        knobs.firstGain = 1.7f * std::pow(18.0f, drive);
        knobs.firstBias = 0;
        knobs.firstRest = 0;
        knobs.secondGain = 1;
        knobs.toneStep = static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
        knobs.modeAmount = 0.30f + 0.65f * drive; // Midrange bite push before symmetric clipping.
        return knobs;
    }
    case TubeDrive::Mode::tube:
        break;
    }

    const double hertz = darkestTone * std::pow(brightestTone / darkestTone, static_cast<double>(tone) / 100);
    knobs.dirty = gain * dirt * gainOf(makeupAt(tubeMakeup, drive));
    knobs.firstGain = 1.5f * std::pow(20.0f, drive);
    knobs.firstBias = leastBias + coldness * knobs.firstGain;
    knobs.firstRest = SoftBend::of(knobs.firstBias);
    knobs.secondGain = 1 + 3 * drive;
    knobs.toneStep = static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
    return knobs;
}

void Tubes::Slot::follow(const TubePair& pair)
{
    if (pair.numbers[place] == number)
        return;
    number = pair.numbers[place];
    for (std::size_t lane = 0; lane < laneCount; ++lane)
        forget(lane);
}

void Tubes::Slot::forget(std::size_t lane)
{
    for (Lanes* each : {&state.low, &state.first.rounded, &state.coupled, &state.second.rounded, &state.bright,
             &state.direct})
        (*each)[lane] = 0;
    warmFor.reset();
}

// Each filter takes a whole part of the stretch before the next one begins, and all of them work with copies. So the
// compiler knows that no result changes the next value to read. Only then does it take several lanes at once.

void Tubes::divide(std::span<const Lanes> sounds, std::span<const TubePair> knobs, Divided& divided)
{
    std::array<Lanes, mostFrames> shares;
    std::array<BassSplit::Point, mostFrames> points;
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        shares[frame].fill(knobs[frame].cleanBass);
        points[frame] = knobs[frame].split;
    }
    const std::size_t frames = sounds.size();
    std::array<BassSplit::Parts, mostFrames> parts;
    split.letThrough(sounds, std::span(shares).first(frames), std::span(points).first(frames),
        std::span(parts).first(frames));
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const Lanes sound = sounds[frame];
        const BassSplit::Parts part = parts[frame];
        const float share = knobs[frame].cleanBass;
        Lanes driven;
        Lanes bass;
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            bass[lane] = share * part.bass[lane];
            driven[lane] = sound[lane] + share * (part.both[lane] - sound[lane]) - bass[lane];
        }
        divided.driven[frame] = driven;
        divided.bass[frame] = bass;
    }
}

void Tubes::letThrough(Stretch& stretch, std::span<const TubePair> knobs, const TubeRates& rates)
{
    for (std::size_t start = 0; start < knobs.size();) {
        const TubePair& first = knobs[start];
        for (Slot& slot : slots)
            slot.follow(first);
        const auto isAnother = [&](const TubePair& pair) {
            return pair.numbers != first.numbers
                || (pair.cleanBass != 0) != (first.cleanBass != 0)
                || (pair.shareOfSecond == 0) != (first.shareOfSecond == 0)
                || (pair.shareOfSecond == 1) != (first.shareOfSecond == 1);
        };
        const auto end = std::ranges::find_if(knobs.subspan(start), isAnother);
        const auto most = static_cast<std::size_t>(end - knobs.subspan(start).begin());
        std::array<Lanes, mostFrames> heard;
        const std::size_t frames = rests.listen(std::span(stretch.sounds).subspan(start, most),
            std::span(stretch.inside).subspan(start, most), heard, rates.framesOfRest,
            [this](std::size_t lane) { forget(lane); });
        const std::span<const Lanes> amounts = std::span(stretch.amounts).subspan(start, frames);
        const std::span<const TubePair> knobsNow = knobs.subspan(start, frames);
        const bool hasCleanBass = std::ranges::any_of(knobsNow, [](const TubePair& pair) { return pair.cleanBass != 0; });

        std::array<Lanes, mostFrames> through;
        if (!hasCleanBass) {
            if (bassWasOn) {
                split = {};
                bassRate = {};
                bassWasOn = false;
            }
            higherRate.letThrough(std::span(heard).first(frames), std::span(through).first(frames),
                rates.momentsInFrame, [&](std::span<Lanes> moments) { play(moments, amounts, knobsNow, rates); });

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
        } else {
            bassWasOn = true;
            Divided divided;
            divide(std::span(heard).first(frames), knobsNow, divided);
            higherRate.letThrough(std::span(divided.driven).first(frames), std::span(through).first(frames),
                rates.momentsInFrame, [&](std::span<Lanes> moments) { play(moments, amounts, knobsNow, rates); });
            std::array<Lanes, mostFrames> bassLate;
            bassRate.letThrough(std::span(divided.bass).first(frames), std::span(bassLate).first(frames),
                rates.momentsInFrame, [](std::span<Lanes>) {});

            const Lanes awake = rests.awake(rates.framesOfRest);
            for (std::size_t frame = 0; frame < frames; ++frame) {
                const Lanes before = stretch.sounds[start + frame];
                const Lanes inside = stretch.inside[start + frame];
                const Lanes amount = amounts[frame];
                const Lanes clean = heard[frame];
                const Lanes dirty = through[frame];
                const Lanes bass = bassLate[frame];
                const float gain = knobsNow[frame].gain;
                Lanes result;
                for (std::size_t lane = 0; lane < laneCount; ++lane) {
                    const float bassShare = 1.0f + amount[lane] * (gain - 1.0f);
                    const float combined = dirty[lane] + bassShare * bass[lane];
                    const float mixed = clean[lane] + inside[lane] * (awake[lane] * combined - clean[lane]);
                    result[lane] = inside[lane] != 0 ? mixed : before[lane];
                }
                stretch.sounds[start + frame] = result;
            }
        }
        start += frames;
    }
}

void Tubes::forget(std::size_t lane)
{
    higherRate.forget(lane);
    bassRate.forget(lane);
    split.turnDown(lane, 0);
    for (Slot& slot : slots)
        slot.forget(lane);
}

void Tubes::play(std::span<Lanes> moments, std::span<const Lanes> amounts, std::span<const TubePair> knobs,
    const TubeRates& rates)
{
    const auto isAlways = [&](float share) {
        return std::ranges::all_of(knobs, [share](const TubePair& pair) { return pair.shareOfSecond == share; });
    };
    if (isAlways(0)) {
        glowSlot(slots[0], knobs.front().modes[0], moments, amounts, knobs, rates);
        return;
    }
    if (isAlways(1)) {
        glowSlot(slots[1], knobs.front().modes[1], moments, amounts, knobs, rates);
        return;
    }

    std::array<Lanes, 4 * mostFrames> room;
    const std::span<Lanes> secondMoments = std::span(room).first(moments.size());
    std::ranges::copy(moments, secondMoments.begin());
    glowSlot(slots[0], knobs.front().modes[0], moments, amounts, knobs, rates);
    glowSlot(slots[1], knobs.front().modes[1], secondMoments, amounts, knobs, rates);
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const float share = knobs[frame].shareOfSecond;
        const std::size_t offset = rates.momentsInFrame * frame;
        for (std::size_t moment = 0; moment < rates.momentsInFrame; ++moment) {
            const Lanes one = moments[offset + moment];
            const Lanes other = secondMoments[offset + moment];
            Lanes both;
            for (std::size_t lane = 0; lane < laneCount; ++lane)
                both[lane] = one[lane] + share * (other[lane] - one[lane]);
            moments[offset + moment] = both;
        }
    }
}

void Tubes::glowSlot(Slot& slot, TubeDrive::Mode mode, std::span<Lanes> moments, std::span<const Lanes> amounts,
    std::span<const TubePair> knobs, const TubeRates& rates)
{
    switch (mode) {
    case TubeDrive::Mode::tube:
        glowTube(slot, moments, amounts, knobs, rates);
        return;
    case TubeDrive::Mode::tape:
        glowTape(slot, moments, amounts, knobs, rates);
        return;
    case TubeDrive::Mode::transistor:
        glowTransistor(slot, moments, amounts, knobs, rates);
        return;
    }
    glowTube(slot, moments, amounts, knobs, rates);
}

/// The knobs can stand elsewhere than a frame ago, and the average has to begin where the sound was with those of now.
void Tubes::warmUpTube(State& state, TubeKnobs knobs)
{
    const auto warm = [](Tube& tube, float gain, float bias) {
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            tube.bend.startAt(lane, gain * tube.rounded[lane] + bias);
    };
    warm(state.first, knobs.firstGain, knobs.firstBias);
    warm(state.second, knobs.secondGain, secondBias);
}

void Tubes::warmUpTape(State& state, TubeKnobs knobs)
{
    for (std::size_t lane = 0; lane < laneCount; ++lane)
        state.tape.startAt(lane, knobs.firstGain * state.first.rounded[lane] + knobs.firstBias);
}

void Tubes::warmUpTransistor(State& state, TubeKnobs knobs)
{
    for (std::size_t lane = 0; lane < laneCount; ++lane)
        state.transistor.startAt(lane, knobs.firstGain * state.first.rounded[lane]);
}

/// There are several moments for each of the knobs and amounts.
void Tubes::glowTube(Slot& slot, std::span<Lanes> moments, std::span<const Lanes> amounts,
    std::span<const TubePair> knobs, const TubeRates& rates)
{
    State now = slot.state;
    const TubeRates steps = rates;
    const std::size_t place = slot.place;
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const TubeKnobs all = knobs[frame].knobs[place];
        const Lanes amount = amounts[frame];
        if (slot.warmFor != all) {
            warmUpTube(now, all);
            slot.warmFor = all;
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
    slot.state = now;
}

void Tubes::glowTape(Slot& slot, std::span<Lanes> moments, std::span<const Lanes> amounts,
    std::span<const TubePair> knobs, const TubeRates& rates)
{
    State now = slot.state;
    const TubeRates steps = rates;
    const std::size_t place = slot.place;
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const TubeKnobs all = knobs[frame].knobs[place];
        const Lanes amount = amounts[frame];
        if (slot.warmFor != all) {
            warmUpTape(now, all);
            slot.warmFor = all;
        }
        for (Lanes& moment : moments.subspan(rates.momentsInFrame * frame, rates.momentsInFrame)) {
            const Lanes sound = moment;
            Lanes intoTape;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                now.coupled[lane] += steps.tapeSubStep * (sound[lane] - now.coupled[lane]);
                const float withoutSub = sound[lane] - now.coupled[lane];
                now.low[lane] += steps.tapeBodyStep * (withoutSub - now.low[lane]);
                const float embodied = withoutSub + all.modeAmount * now.low[lane];
                now.first.rounded[lane] += steps.tapeRoundStep * (embodied - now.first.rounded[lane]);
                intoTape[lane] = all.firstGain * now.first.rounded[lane] + all.firstBias;
            }
            const Lanes bent = now.tape.next(intoTape);
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                const float thick = bent[lane] - all.firstRest;
                now.second.rounded[lane] += steps.tapeSoftStep * (thick - now.second.rounded[lane]);
                const float rounded = thick + all.secondGain * (now.second.rounded[lane] - thick);
                now.bright[lane] += all.toneStep * (rounded - now.bright[lane]);
                now.direct[lane] += steps.directStep * (now.bright[lane] - now.direct[lane]);
                const float through = all.clean * sound[lane] + all.dirty * (now.bright[lane] - now.direct[lane]);
                result[lane] = sound[lane] + amount[lane] * (through - sound[lane]);
            }
            moment = result;
        }
    }
    slot.state = now;
}

void Tubes::glowTransistor(Slot& slot, std::span<Lanes> moments, std::span<const Lanes> amounts,
    std::span<const TubePair> knobs, const TubeRates& rates)
{
    State now = slot.state;
    const TubeRates steps = rates;
    const std::size_t place = slot.place;
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const TubeKnobs all = knobs[frame].knobs[place];
        const Lanes amount = amounts[frame];
        if (slot.warmFor != all) {
            warmUpTransistor(now, all);
            slot.warmFor = all;
        }
        for (Lanes& moment : moments.subspan(rates.momentsInFrame * frame, rates.momentsInFrame)) {
            const Lanes sound = moment;
            Lanes intoTrans;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                now.low[lane] += steps.transLowStep * (sound[lane] - now.low[lane]);
                const float tight = sound[lane] - transThinning * now.low[lane];
                now.coupled[lane] += steps.transMidHighStep * (tight - now.coupled[lane]);
                now.second.rounded[lane] += steps.transMidLowStep * (now.coupled[lane] - now.second.rounded[lane]);
                const float bitten = tight + all.modeAmount * (now.coupled[lane] - now.second.rounded[lane]);
                now.first.rounded[lane] += steps.transRoundStep * (bitten - now.first.rounded[lane]);
                intoTrans[lane] = all.firstGain * now.first.rounded[lane];
            }
            const Lanes crunched = now.transistor.next(intoTrans);
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                now.bright[lane] += all.toneStep * (crunched[lane] - now.bright[lane]);
                now.direct[lane] += steps.directStep * (now.bright[lane] - now.direct[lane]);
                const float through = all.clean * sound[lane] + all.dirty * (now.bright[lane] - now.direct[lane]);
                result[lane] = sound[lane] + amount[lane] * (through - sound[lane]);
            }
            moment = result;
        }
    }
    slot.state = now;
}

bool Tubes::isSilent(const TubeRates& rates) const
{
    return rests.isAllAtRest(rates.framesOfRest);
}

} // namespace iconsequence
