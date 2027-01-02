#include "synth/mix/EqBandFilter.h"
#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <tuple>
#include <utility>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.
constexpr int stepsOfSlide = framesPerSlide / static_cast<int>(EqBandFilter::framesInStep);

constexpr float silence = 1e-5f; // -100 dB.
constexpr float mostKept = 1e6f; ///< No sound gets there.
constexpr float thresholdRangeDecibels = 12.0f; ///< Full Gain is reached this far above Threshold.
constexpr float reactionSnap = 1e-4f;

/// Automation works its values out, and none of them may break the filter. NaN counts as the lowest one.
HeardValue heldWithin(HeardValue value, float lowest, float highest)
{
    value.now = value.now >= lowest ? std::min(value.now, highest) : lowest;
    return value;
}

HeardEqBand heldWithin(const HeardEqBand& band)
{
    const auto part = band.part == EqBand::Part::middle || band.part == EqBand::Part::sides ? band.part
                                                                                            : EqBand::Part::stereo;
    const HeardValue threshold = hasThreshold(band.type) && band.threshold.now >= static_cast<float>(EqThreshold::lowest)
        ? heldWithin(band.threshold, EqThreshold::lowest, EqThreshold::highest)
        : HeardValue{static_cast<float>(eqThresholdOff)};
    return {.type = band.type,
        .frequency = heldWithin(band.frequency, EqFrequency::lowest, EqFrequency::highest),
        .gain = heldWithin(band.gain, EqGain::lowest / 2.0f, EqGain::highest / 2.0f),
        .q = heldWithin(band.q, EqQ::lowest / 10.0f, EqQ::highest / 10.0f),
        // What nobody hears sets nothing in motion.
        .slope = hasSlope(band.type) ? band.slope : EqBand::Slope::of12,
        .shift = hasShift(band.type) ? heldWithin(band.shift, -1, 1) : HeardValue{},
        .part = part,
        .threshold = threshold};
}

EqCoefficients designDetector(EqBand::Type type, double hertz, double q, double sampleRate)
{
    if (type == EqBand::Type::lowShelf)
        return designFilter(EqBand::Type::lowPass, hertz, 0, std::numbers::sqrt2 / 2, sampleRate);
    if (type == EqBand::Type::highShelf)
        return designFilter(EqBand::Type::highPass, hertz, 0, std::numbers::sqrt2 / 2, sampleRate);
    // Bell: a single unit-gain band-pass around the band's frequency with its Q.
    const double clamped = std::min(hertz, 0.46 * sampleRate);
    const double g = std::tan(std::numbers::pi * clamped / sampleRate);
    const double k = 1.0 / q;
    return {static_cast<float>(g), static_cast<float>(k), 0.0f, static_cast<float>(k), 0.0f};
}

float middleTargetOf(EqBand::Part part)
{
    return part == EqBand::Part::sides ? 0.0f : 1.0f;
}

float sidesTargetOf(EqBand::Part part)
{
    return part == EqBand::Part::middle ? 0.0f : 1.0f;
}

void stereoToMidSide(EqBandFilter::Lanes& lanes)
{
    for (std::size_t lane = 0; lane < lanes.size(); lane += 2) {
        const float left = lanes[lane];
        const float right = lanes[lane + 1];
        lanes[lane] = 0.5f * (left + right);
        lanes[lane + 1] = 0.5f * (left - right);
    }
}

void midSideToStereo(EqBandFilter::Lanes& lanes)
{
    for (std::size_t lane = 0; lane < lanes.size(); lane += 2) {
        const float middle = lanes[lane];
        const float sides = lanes[lane + 1];
        lanes[lane] = middle + sides;
        lanes[lane + 1] = middle - sides;
    }
}

/// A shelf, a low pass and a high pass lift the tones at their edge by about Q. All of its shift makes the hill of a
/// shelf higher, by less than its gain.
float mostLiftOf(const HeardEqBand& band)
{
    if (band.type == EqBand::Type::off || band.type == EqBand::Type::bandPass)
        return 1;
    const float ofGain = hasGain(band.type) ? std::pow(10.0f, band.gain.now / 20) : 1.0f;
    const float ofEdge = band.type == EqBand::Type::bell ? 1.0f : band.q.now;
    const float ofShift = std::pow(10.0f, std::abs(band.gain.now) / 20 * std::max(band.shift.now, 0.0f));
    return std::max(ofGain, 1.0f) * std::max(ofEdge, 1.0f) * ofShift;
}

} // namespace

// The filter is the trapezoidal state variable filter that Andrew Simper describes in "Linear Trapezoidal Integrated
// SVF" (Cytomic, 2013), written here from its formulas. It stays stable however fast its settings move.

EqBandFilter::EqBandFilter(int bandNumber, double sampleRateToUse)
    : EqBandFilter(bandNumber, sampleRateToUse, fullLevel)
{
}

EqBandFilter::EqBandFilter(int bandNumber, double sampleRateToUse, float levelOfZero)
    : sampleRate(sampleRateToUse)
    , stepsOfMove(std::max(1, static_cast<int>(moveSeconds * sampleRateToUse / framesInStep)))
    , loudness(sampleRateToUse, levelOfZero)
{
    change.jumpTo(1);
    middleShare.jumpTo(1);
    sidesShare.jumpTo(1);
    threshold.jumpTo(0);
    updateEnvelopeSpeed(1000);
    follow(asHeard(Eq{}).bands[static_cast<std::size_t>(bandNumber)], true);
}

void EqBandFilter::follow(const HeardEqBand& asked, bool atOnce)
{
    const HeardEqBand wanted = heldWithin(asked);
    if (wanted != settings) {
        const bool isUnheard = settings.type == EqBand::Type::off && change.isStill(); // So nobody can hear a jump.
        const bool partIsUnheard = countNow == 0 && !changesSound();
        const bool hadThreshold = isThresholdOn();
        const bool areOtherFilters = wanted.type != settings.type || wanted.slope != settings.slope;
        if (areOtherFilters) {
            // Start the fade at the gain actually heard before Threshold stops acting on the band.
            if (hadThreshold && !hasThreshold(wanted.type) && reaction < 1.0f) {
                for (Filter& filter : filters)
                    filter.end = filter.end.unheard().towards(filter.end, reaction);
                reaction = 1;
            }
            countBeforeChange = filtersInUse();
            for (Filter& filter : filters)
                filter.beforeChange = filter.end;
            change.jumpTo(0);
            change.moveTo(1, stepsOfMove);
        }
        settings = wanted;
        lift = mostLiftOf(settings);
        const auto go = [&](SmoothGain& value, float target, bool slides) {
            if (isUnheard)
                value.jumpTo(target);
            else if (slides)
                value.followTo(target, stepsOfSlide);
            else
                value.moveTo(target, stepsOfMove);
        };
        go(tuning, std::log2(wanted.frequency.now), wanted.frequency.slides);
        go(gain, wanted.gain.now, wanted.gain.slides);
        go(width, std::log2(wanted.q.now), wanted.q.slides);
        go(shift, wanted.shift.now, wanted.shift.slides);
        const auto goPart = [&](SmoothGain& value, float& begin, float& end, float target) {
            if (partIsUnheard) {
                value.jumpTo(target);
                begin = end = target;
            }
            else
                value.moveTo(target, stepsOfMove);
        };
        goPart(middleShare, beginMiddle, endMiddle, middleTargetOf(wanted.part));
        goPart(sidesShare, beginSides, endSides, sidesTargetOf(wanted.part));
        const bool isQuiet = partIsUnheard || (isSilent() && loudness.isNothing());
        if (isThresholdOn()) {
            if (isQuiet || !hadThreshold) {
                threshold.jumpTo(wanted.threshold.now);
                beginThreshold = endThreshold = wanted.threshold.now;
            }
            else if (wanted.threshold.slides)
                threshold.followTo(wanted.threshold.now, stepsOfSlide);
            else
                threshold.moveTo(wanted.threshold.now, stepsOfMove);
            if (isQuiet)
                reaction = 0;
        }
        else if (isQuiet)
            reaction = 1;
        if (areOtherFilters)
            tuneThoseThatComeIn();
    }
    if (atOnce)
        arrive();
}

bool EqBandFilter::isStill() const
{
    return tuning.isStill() && gain.isStill() && width.isStill() && shift.isStill() && change.isStill();
}

bool EqBandFilter::isThresholdOn() const
{
    return hasThreshold(settings.type) && settings.threshold.now >= static_cast<float>(EqThreshold::lowest);
}

void EqBandFilter::arrive()
{
    const bool wantThreshold = isThresholdOn();
    const bool partIsThere = middleShare.isStill() && sidesShare.isStill() && beginMiddle == middleShare.now()
        && endMiddle == middleShare.now() && beginSides == sidesShare.now() && endSides == sidesShare.now()
        && inMidSide == (settings.part != EqBand::Part::stereo);
    const bool thresholdIsThere = threshold.isStill() && beginThreshold == threshold.now()
        && endThreshold == threshold.now() && thresholdOnNow == wantThreshold && detectorPartNow == settings.part
        && (wantThreshold ? (!loudness.isNothing() || reaction == 0.0f) : reaction == 1.0f);
    if (!moves && isStill() && partIsThere && thresholdIsThere)
        return;
    for (SmoothGain* value : {&tuning, &gain, &width, &shift, &change, &middleShare, &sidesShare, &threshold})
        value->arrive();
    beginMiddle = endMiddle = middleShare.now();
    beginSides = endSides = sidesShare.now();
    beginThreshold = endThreshold = threshold.now();
    thresholdOnNow = wantThreshold;
    detectorPartNow = settings.part;
    if (!thresholdOnNow)
        reaction = 1;
    else if (loudness.isNothing())
        reaction = 0;
    setMidSide(settings.part != EqBand::Part::stereo);
    goTo(design(tuning.now(), gain.now(), width.now(), shift.now()), 1);
    for (Filter& filter : filters)
        filter.begin = filter.end;
    moves = wasCut = false;
    countNow = changesSound() ? filtersInUse() : 0;
    listensNow = countNow > 0 && (thresholdOnNow || reaction < 1.0f);
    if (listensNow) {
        const double hertz = std::exp2(tuning.now());
        detectorFilter = designDetector(settings.type, hertz, std::exp2(width.now()), sampleRate);
        updateEnvelopeSpeed(hertz);
        detectorReady = true;
    }
    else
        forgetDetector();
}

/// A band that is off leaves every sound as it is. At 0 dB, a bell and a shelf do too, wherever they stand.
bool EqBandFilter::changesSound() const
{
    if (!change.isStill())
        return true;
    if (hasGain(settings.type))
        return !gain.isStill() || gain.now() != 0;
    return settings.type != EqBand::Type::off;
}

/// While the type or the slope changes, one of the two may have more filters than the other.
std::size_t EqBandFilter::filtersInUse() const
{
    const std::size_t count = filterCountOf(settings.type, settings.slope);
    return change.isStill() ? count : std::max(count, countBeforeChange);
}

EqFilters EqBandFilter::design(double octaves, double decibels, double octavesOfQ, double shiftNow) const
{
    return designEqBand({.type = settings.type,
                            .hertz = std::exp2(octaves),
                            .decibels = decibels,
                            .q = std::exp2(octavesOfQ),
                            .slope = settings.slope,
                            .shift = shiftNow},
        sampleRate);
}

/// Or they would slide from wherever they stood when they were last in use.
void EqBandFilter::tuneThoseThatComeIn()
{
    const EqFilters wanted = design(tuning.now(), gain.now(), width.now(), shift.now());
    for (std::size_t number = countBeforeChange; number < wanted.count; ++number)
        filters[number].end = wanted.all[number].unheard();
}

/// A filter that only one of the two has comes in or goes out, and stands still meanwhile.
void EqBandFilter::goTo(const EqFilters& wanted, float shareOfChange)
{
    for (std::size_t number = 0; number < filters.size(); ++number) {
        Filter& filter = filters[number];
        const EqCoefficients& before = filter.beforeChange;
        const EqCoefficients& target = wanted.all[number];
        const EqCoefficients to = number < wanted.count ? target : before.unheard();
        const EqCoefficients from = number < countBeforeChange ? before : target.unheard();
        // At 1, the sum could miss the end by a last bit for ever.
        filter.end = shareOfChange < 1 ? from.towards(to, shareOfChange) : to;
    }
}

void EqBandFilter::setMidSide(bool want)
{
    if (want == inMidSide)
        return;
    // The filter is linear, so transforming its memory keeps the sound going without a jump.
    for (Filter& filter : filters)
        if (!filter.isEmpty) {
            if (want) {
                stereoToMidSide(filter.first);
                stereoToMidSide(filter.second);
            }
            else {
                midSideToStereo(filter.first);
                midSideToStereo(filter.second);
            }
        }
    inMidSide = want;
}

void EqBandFilter::updateEnvelopeSpeed(double hertz)
{
    const double slower = std::clamp(250.0 / std::max(hertz, 20.0), 1.0, 6.0);
    const double attackMs = std::min(5.0 * slower, 30.0);
    const double releaseMs = std::min(150.0 * slower, 350.0);
    attackStep = 1.0f - static_cast<float>(std::exp(-1000.0 / (attackMs * sampleRate)));
    releaseRest = static_cast<float>(std::exp(-1000.0 / (releaseMs * sampleRate)));
}

void EqBandFilter::forgetDetector()
{
    loudness.forget();
    detectorFirst.fill(0);
    detectorSecond.fill(0);
    detectorReady = false;
}

void EqBandFilter::cutStep(std::size_t frames)
{
    const float share = static_cast<float>(frames) / static_cast<float>(framesInStep);
    if (moves) {
        for (Filter& filter : filters)
            filter.end = filter.begin.towards(filter.end, share);
        wasCut = true;
    }
    if (beginMiddle != endMiddle || beginSides != endSides) {
        endMiddle = beginMiddle + share * (endMiddle - beginMiddle);
        endSides = beginSides + share * (endSides - beginSides);
    }
    if (beginThreshold != endThreshold)
        endThreshold = beginThreshold + share * (endThreshold - beginThreshold);
}

void EqBandFilter::beginStep(
    const Lanes& isUsed, const Lanes& loudestBefore, float liftAfter, std::size_t laneCount)
{
    for (Filter& filter : filters)
        filter.begin = filter.end;
    countNow = changesSound() ? filtersInUse() : 0;
    moves = std::exchange(wasCut, false) || !isStill();
    if (moves) {
        const EqFilters wanted = design(tuning.next(), gain.next(), width.next(), shift.next());
        goTo(wanted, change.next());
    }
    beginMiddle = endMiddle;
    beginSides = endSides;
    endMiddle = middleShare.next();
    endSides = sidesShare.next();
    const bool wantMidSide = settings.part != EqBand::Part::stereo || beginMiddle != 1.0f || endMiddle != 1.0f
        || beginSides != 1.0f || endSides != 1.0f;
    setMidSide(wantMidSide);
    beginThreshold = endThreshold;
    endThreshold = threshold.next();
    thresholdOnNow = isThresholdOn();
    detectorPartNow = settings.part;
    listensNow = countNow > 0 && (thresholdOnNow || reaction < 1.0f);
    if (listensNow) {
        if (!detectorReady || moves) {
            const double hertz = std::exp2(tuning.now());
            detectorFilter = designDetector(settings.type, hertz, std::exp2(width.now()), sampleRate);
            updateEnvelopeSpeed(hertz);
            detectorReady = true;
        }
        float incomingNow = 0;
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            if (isUsed[lane] != 0)
                incomingNow = std::max(incomingNow, loudestBefore[lane]);
        for (std::size_t side = 0; side < 2; ++side) {
            const float rest = std::abs(detectorFirst[side]) + std::abs(detectorSecond[side]);
            if (!(rest <= mostKept) || (incomingNow < silence && rest < silence))
                detectorFirst[side] = detectorSecond[side] = 0.0f;
        }
    }
    else {
        if (detectorReady)
            forgetDetector();
        if (countNow == 0)
            reaction = thresholdOnNow ? 0.0f : 1.0f;
    }
    // What an unused filter still remembers would be heard much later, when it is used again.
    for (std::size_t number = countNow; number < filters.size(); ++number)
        filters[number].forget();
    for (std::size_t number = countNow; number-- > 0;) {
        filters[number].forgetSilence(isUsed, loudestBefore, liftAfter, laneCount, inMidSide);
        liftAfter *= filters[number].end.mostLift();
    }
}

template <typename Frame>
void EqBandFilter::letThrough(
    std::span<Frame> frames, std::size_t firstFrame, std::span<const StereoFrame> incoming, float* peakReaction)
{
    if (!listensNow && !inMidSide) {
        if (peakReaction != nullptr)
            *peakReaction = std::max(*peakReaction, reaction);
        for (std::size_t number = 0; number < countNow; ++number)
            filters[number].letThrough(frames, firstFrame, moves);
        return;
    }
    std::array<float, framesInStep> reactions{};
    if (listensNow) {
        const float open = 1 / (1 + detectorFilter.tuning * (detectorFilter.tuning + detectorFilter.damping));
        const float opened = detectorFilter.tuning * open;
        const float openedTwice = detectorFilter.tuning * opened;
        for (std::size_t frame = 0; frame < frames.size(); ++frame) {
            StereoFrame heard{};
            for (std::size_t side = 0; side < 2; ++side) {
                const float in = incoming.empty() ? 0.0f : incoming[frame][side];
                const float driven = in - detectorSecond[side];
                const float band = open * detectorFirst[side] + opened * driven;
                const float low = detectorSecond[side] + opened * detectorFirst[side] + openedTwice * driven;
                heard[side] = detectorFilter.inputShare * in + detectorFilter.bandShare * band
                    + detectorFilter.lowShare * low;
                detectorFirst[side] = 2 * band - detectorFirst[side];
                detectorSecond[side] = 2 * low - detectorSecond[side];
            }
            const float level = detectorPartNow == EqBand::Part::middle
                ? std::abs(0.5f * (heard[0] + heard[1]))
                : detectorPartNow == EqBand::Part::sides
                    ? std::abs(0.5f * (heard[0] - heard[1]))
                    : std::max(std::abs(heard[0]), std::abs(heard[1]));
            loudness.add(level);
            float aim = 1.0f;
            if (thresholdOnNow) {
                const float share = static_cast<float>(firstFrame + frame + 1) / static_cast<float>(framesInStep);
                const float line = beginThreshold + share * (endThreshold - beginThreshold);
                aim = std::clamp((loudness.decibels() - line) / thresholdRangeDecibels, 0.0f, 1.0f);
            }
            reaction = aim > reaction ? reaction + attackStep * (aim - reaction)
                                      : aim + releaseRest * (reaction - aim);
            if (aim == 0 && reaction < reactionSnap)
                reaction = 0;
            if (aim == 1 && 1.0f - reaction < reactionSnap)
                reaction = 1;
            reactions[frame] = reaction;
        }
        if (peakReaction != nullptr)
            for (std::size_t frame = 0; frame < frames.size(); ++frame)
                *peakReaction = std::max(*peakReaction, reactions[frame]);
    }
    else if (peakReaction != nullptr) {
        *peakReaction = std::max(*peakReaction, reaction);
    }
    constexpr std::size_t lanes = std::tuple_size_v<Frame>;
    if (!inMidSide) {
        std::array<Frame, framesInStep> filtered{};
        std::copy(frames.begin(), frames.end(), filtered.begin());
        const auto filteredSpan = std::span(filtered).first(frames.size());
        for (std::size_t number = 0; number < countNow; ++number)
            filters[number].letThrough(filteredSpan, firstFrame, moves);
        for (std::size_t frame = 0; frame < frames.size(); ++frame) {
            const float scale = reactions[frame];
            if (scale == 0)
                continue;
            for (std::size_t lane = 0; lane < lanes; ++lane)
                frames[frame][lane] += scale * (filtered[frame][lane] - frames[frame][lane]);
        }
        return;
    }
    std::array<Frame, framesInStep> ms{};
    for (std::size_t frame = 0; frame < frames.size(); ++frame)
        for (std::size_t lane = 0; lane < lanes; lane += 2) {
            const float left = frames[frame][lane];
            const float right = frames[frame][lane + 1];
            ms[frame][lane] = 0.5f * (left + right);
            ms[frame][lane + 1] = 0.5f * (left - right);
        }
    std::array<Frame, framesInStep> filtered = ms;
    const auto filteredSpan = std::span(filtered).first(frames.size());
    for (std::size_t number = 0; number < countNow; ++number)
        filters[number].letThrough(filteredSpan, firstFrame, moves);
    for (std::size_t frame = 0; frame < frames.size(); ++frame) {
        const float share = static_cast<float>(firstFrame + frame + 1) / static_cast<float>(framesInStep);
        const float scale = listensNow ? reactions[frame] : 1.0f;
        const float middle = scale * (beginMiddle + share * (endMiddle - beginMiddle));
        const float sides = scale * (beginSides + share * (endSides - beginSides));
        for (std::size_t lane = 0; lane < lanes; lane += 2) {
            const float dMiddle = middle != 0 ? middle * (filtered[frame][lane] - ms[frame][lane]) : 0.0f;
            const float dSides = sides != 0 ? sides * (filtered[frame][lane + 1] - ms[frame][lane + 1]) : 0.0f;
            frames[frame][lane] += dMiddle + dSides;
            frames[frame][lane + 1] += dMiddle - dSides;
        }
    }
}

/// The rest of a sound that has ended would never end by itself. What a track that goes past it still remembers would be
/// heard much later, when it goes through again. One broken sample must not stay either.
void EqBandFilter::Filter::forgetSilence(
    const Lanes& isUsed, const Lanes& loudestBefore, float liftAfter, std::size_t laneCount, bool isMidSide)
{
    const float ownLift = std::max(1.0f, std::abs(end.bandShare) + std::abs(end.lowShare));
    const float limit = silence / (ownLift * liftAfter);
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        const float rest = std::abs(first[lane]) + std::abs(second[lane]);
        const float incoming = isMidSide
            ? std::max(loudestBefore[lane & ~std::size_t{1}], loudestBefore[lane | std::size_t{1}])
            : loudestBefore[lane];
        const bool isHeard = incoming >= limit || rest >= limit;
        const bool goesOn = isUsed[lane] != 0 && isHeard && rest <= mostKept; // Not for NaN.
        first[lane] = goesOn ? first[lane] : 0.0f;
        second[lane] = goesOn ? second[lane] : 0.0f;
    }
}

template <typename Frame>
void EqBandFilter::Filter::letThrough(std::span<Frame> frames, std::size_t firstFrame, bool isMoving)
{
    isEmpty = false;
    for (std::size_t frame = 0; frame < frames.size(); ++frame) {
        const float share = static_cast<float>(firstFrame + frame + 1) / static_cast<float>(framesInStep);
        const EqCoefficients now = isMoving ? begin.towards(end, share) : end;
        const float open = 1 / (1 + now.tuning * (now.tuning + now.damping));
        const float opened = now.tuning * open;
        const float openedTwice = now.tuning * opened;

        Frame& sounds = frames[frame];
        for (std::size_t lane = 0; lane < sounds.size(); ++lane) {
            const float driven = sounds[lane] - second[lane];
            const float band = open * first[lane] + opened * driven;
            const float low = second[lane] + opened * first[lane] + openedTwice * driven;
            sounds[lane] = now.inputShare * sounds[lane] + now.bandShare * band + now.lowShare * low;
            first[lane] = 2 * band - first[lane];
            second[lane] = 2 * low - second[lane];
        }
    }
}

void EqBandFilter::Filter::forget()
{
    if (std::exchange(isEmpty, true))
        return;
    first.fill(0);
    second.fill(0);
}

void EqBandFilter::turnDown(const std::array<float, trackCount>& gains, float overallGain)
{
    for (Filter& filter : filters)
        for (Lanes* half : {&filter.first, &filter.second})
            for (std::size_t lane = 0; lane < half->size(); ++lane)
                (*half)[lane] *= gains[lane / 2];
    for (std::size_t side = 0; side < 2; ++side) {
        detectorFirst[side] *= overallGain;
        detectorSecond[side] *= overallGain;
    }
    loudness.turnDown(overallGain);
}

void EqBandFilter::startAfresh()
{
    forgetDetector();
    reaction = isThresholdOn() ? 0.0f : 1.0f;
}

bool EqBandFilter::Filter::isSilent() const
{
    const auto isNothing = [](float value) { return value == 0; };
    return isEmpty || (std::ranges::all_of(first, isNothing) && std::ranges::all_of(second, isNothing));
}

bool EqBandFilter::isSilent() const
{
    return std::ranges::all_of(filters, &Filter::isSilent);
}

bool EqBandFilter::isAtRest() const
{
    if (!isSilent())
        return false;
    return isThresholdOn() ? loudness.isNothing() && reaction == 0.0f : reaction == 1.0f;
}

template void EqBandFilter::letThrough(std::span<Lanes>, std::size_t, std::span<const StereoFrame>, float*);
template void EqBandFilter::letThrough(std::span<FewLanes>, std::size_t, std::span<const StereoFrame>, float*);

namespace {

/// Only the fields that Solo hears: Gain, Shift and Threshold do not count.
HeardEqBand soloFieldsOf(const HeardEqBand& band)
{
    HeardEqBand clean = heldWithin(band);
    clean.gain = {};
    clean.shift = {};
    clean.threshold = {static_cast<float>(eqThresholdOff)};
    return clean;
}

} // namespace

EqSoloFilter::EqSoloFilter(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , stepsOfMove(std::max(1, static_cast<int>(moveSeconds * sampleRateToUse / framesInStep)))
{
    mix.jumpTo(0);
    change.jumpTo(1);
    middleShare.jumpTo(1);
    sidesShare.jumpTo(1);
    tuning.jumpTo(std::log2(1000.0f));
    width.jumpTo(0);
}

void EqSoloFilter::follow(const std::optional<HeardEqBand>& asked, bool atOnce)
{
    if (!asked || asked->type == EqBand::Type::off) {
        if (isOn) {
            isOn = false;
            mix.moveTo(0, stepsOfMove);
        }
        if (atOnce)
            arrive();
        return;
    }
    const HeardEqBand wanted = soloFieldsOf(*asked);
    const bool wasOff = !activeNow && !isOn && mix.isStill();
    isOn = true;
    mix.moveTo(1, stepsOfMove);
    if (wasOff) {
        settings = wanted;
        tuning.jumpTo(std::log2(wanted.frequency.now));
        width.jumpTo(std::log2(wanted.q.now));
        middleShare.jumpTo(middleTargetOf(wanted.part));
        sidesShare.jumpTo(sidesTargetOf(wanted.part));
        beginMiddle = endMiddle = middleShare.now();
        beginSides = endSides = sidesShare.now();
        change.jumpTo(1);
        countBeforeChange = 0;
        const EqFilters target = design(tuning.now(), width.now());
        goTo(target, 1);
        for (Filter& filter : filters)
            filter.begin = filter.end;
        countNow = target.count;
    }
    else if (wanted != settings) {
        const bool areOtherFilters = wanted.type != settings.type || wanted.slope != settings.slope;
        if (areOtherFilters) {
            countBeforeChange = filtersInUse();
            for (Filter& filter : filters)
                filter.beforeChange = filter.end;
            change.jumpTo(0);
            change.moveTo(1, stepsOfMove);
        }
        settings = wanted;
        const auto go = [&](SmoothGain& value, float target, bool slides) {
            if (slides)
                value.followTo(target, stepsOfSlide);
            else
                value.moveTo(target, stepsOfMove);
        };
        go(tuning, std::log2(wanted.frequency.now), wanted.frequency.slides);
        go(width, std::log2(wanted.q.now), wanted.q.slides);
        middleShare.moveTo(middleTargetOf(wanted.part), stepsOfMove);
        sidesShare.moveTo(sidesTargetOf(wanted.part), stepsOfMove);
        if (areOtherFilters)
            tuneThoseThatComeIn();
    }
    if (atOnce)
        arrive();
}

bool EqSoloFilter::isStill() const
{
    return tuning.isStill() && width.isStill() && change.isStill();
}

std::size_t EqSoloFilter::filtersInUse() const
{
    const std::size_t count = soloFilterCountOf(settings.type, settings.slope);
    return change.isStill() ? count : std::max(count, countBeforeChange);
}

EqFilters EqSoloFilter::design(double octaves, double octavesOfQ) const
{
    return designEqSolo(
        {.type = settings.type, .hertz = std::exp2(octaves), .decibels = 0, .q = std::exp2(octavesOfQ),
            .slope = settings.slope},
        sampleRate);
}

void EqSoloFilter::tuneThoseThatComeIn()
{
    const EqFilters wanted = design(tuning.now(), width.now());
    for (std::size_t number = countBeforeChange; number < wanted.count; ++number)
        filters[number].end = wanted.all[number].unheard();
}

void EqSoloFilter::goTo(const EqFilters& wanted, float shareOfChange)
{
    for (std::size_t number = 0; number < filters.size(); ++number) {
        Filter& filter = filters[number];
        const EqCoefficients& before = filter.beforeChange;
        const EqCoefficients& target = wanted.all[number];
        const EqCoefficients to = number < wanted.count ? target : before.unheard();
        const EqCoefficients from = number < countBeforeChange ? before : target.unheard();
        filter.end = shareOfChange < 1 ? from.towards(to, shareOfChange) : to;
    }
}

void EqSoloFilter::arrive()
{
    for (SmoothGain* value : {&mix, &tuning, &width, &change, &middleShare, &sidesShare})
        value->arrive();
    beginMix = endMix = mix.now();
    beginMiddle = endMiddle = middleShare.now();
    beginSides = endSides = sidesShare.now();
    activeNow = beginMix != 0.0f || endMix != 0.0f;
    if (activeNow) {
        const EqFilters wanted = design(tuning.now(), width.now());
        goTo(wanted, 1);
        for (Filter& filter : filters)
            filter.begin = filter.end;
        countNow = wanted.count;
    }
    else {
        countNow = 0;
        for (Filter& filter : filters)
            filter.forget();
    }
    moves = wasCut = false;
}

void EqSoloFilter::cutStep(std::size_t frames)
{
    const float share = static_cast<float>(frames) / static_cast<float>(framesInStep);
    if (moves) {
        for (Filter& filter : filters)
            filter.end = filter.begin.towards(filter.end, share);
        wasCut = true;
    }
    if (beginMix != endMix)
        endMix = beginMix + share * (endMix - beginMix);
    if (beginMiddle != endMiddle || beginSides != endSides) {
        endMiddle = beginMiddle + share * (endMiddle - beginMiddle);
        endSides = beginSides + share * (endSides - beginSides);
    }
}

void EqSoloFilter::beginStep(const Lanes& isUsed, const Lanes& loudestBefore, std::size_t laneCount)
{
    beginMix = endMix;
    endMix = mix.next();
    activeNow = beginMix != 0.0f || endMix != 0.0f;
    if (!activeNow) {
        countNow = 0;
        moves = wasCut = false;
        for (Filter& filter : filters)
            filter.forget();
        return;
    }
    for (Filter& filter : filters)
        filter.begin = filter.end;
    countNow = filtersInUse();
    moves = std::exchange(wasCut, false) || !isStill();
    if (moves) {
        const EqFilters wanted = design(tuning.next(), width.next());
        goTo(wanted, change.next());
    }
    beginMiddle = endMiddle;
    beginSides = endSides;
    endMiddle = middleShare.next();
    endSides = sidesShare.next();
    for (std::size_t number = countNow; number < filters.size(); ++number)
        filters[number].forget();
    for (std::size_t number = countNow; number-- > 0;)
        filters[number].forgetSilence(isUsed, loudestBefore, laneCount);
}

template <typename Frame>
void EqSoloFilter::letThrough(std::span<const Frame> dry, std::span<Frame> wet, std::size_t firstFrame)
{
    std::array<Frame, framesInStep> solo{};
    std::copy(dry.begin(), dry.end(), solo.begin());
    const auto soloSpan = std::span(solo).first(dry.size());
    for (std::size_t number = 0; number < countNow; ++number)
        filters[number].letThrough(soloSpan, firstFrame, moves);
    constexpr std::size_t lanes = std::tuple_size_v<Frame>;
    for (std::size_t frame = 0; frame < dry.size(); ++frame) {
        const float share = static_cast<float>(firstFrame + frame + 1) / static_cast<float>(framesInStep);
        const float mixNow = beginMix + share * (endMix - beginMix);
        const float mid = beginMiddle + share * (endMiddle - beginMiddle);
        const float side = beginSides + share * (endSides - beginSides);
        for (std::size_t lane = 0; lane < lanes; lane += 2) {
            const float sL = solo[frame][lane];
            const float sR = solo[frame][lane + 1];
            const float m = mid * 0.5f * (sL + sR);
            const float s = side * 0.5f * (sL - sR);
            const float outL = m + s;
            const float outR = m - s;
            wet[frame][lane] += mixNow * (outL - wet[frame][lane]);
            wet[frame][lane + 1] += mixNow * (outR - wet[frame][lane + 1]);
        }
    }
}

void EqSoloFilter::Filter::forgetSilence(const Lanes& isUsed, const Lanes& loudestBefore, std::size_t laneCount)
{
    const float ownLift = std::max(1.0f, std::abs(end.bandShare) + std::abs(end.lowShare));
    const float limit = silence / ownLift;
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        const float rest = std::abs(first[lane]) + std::abs(second[lane]);
        const bool isHeard = loudestBefore[lane] >= limit || rest >= limit;
        const bool goesOn = isUsed[lane] != 0 && isHeard && rest <= mostKept;
        first[lane] = goesOn ? first[lane] : 0.0f;
        second[lane] = goesOn ? second[lane] : 0.0f;
    }
}

template <typename Frame>
void EqSoloFilter::Filter::letThrough(std::span<Frame> frames, std::size_t firstFrame, bool isMoving)
{
    isEmpty = false;
    for (std::size_t frame = 0; frame < frames.size(); ++frame) {
        const float share = static_cast<float>(firstFrame + frame + 1) / static_cast<float>(framesInStep);
        const EqCoefficients now = isMoving ? begin.towards(end, share) : end;
        const float open = 1 / (1 + now.tuning * (now.tuning + now.damping));
        const float opened = now.tuning * open;
        const float openedTwice = now.tuning * opened;

        Frame& sounds = frames[frame];
        for (std::size_t lane = 0; lane < sounds.size(); ++lane) {
            const float driven = sounds[lane] - second[lane];
            const float band = open * first[lane] + opened * driven;
            const float low = second[lane] + opened * first[lane] + openedTwice * driven;
            sounds[lane] = now.inputShare * sounds[lane] + now.bandShare * band + now.lowShare * low;
            first[lane] = 2 * band - first[lane];
            second[lane] = 2 * low - second[lane];
        }
    }
}

void EqSoloFilter::Filter::forget()
{
    if (std::exchange(isEmpty, true))
        return;
    first.fill(0);
    second.fill(0);
}

bool EqSoloFilter::Filter::isSilent() const
{
    const auto isNothing = [](float value) { return value == 0; };
    return isEmpty || (std::ranges::all_of(first, isNothing) && std::ranges::all_of(second, isNothing));
}

void EqSoloFilter::turnDown(const std::array<float, trackCount>& gains)
{
    for (Filter& filter : filters)
        for (Lanes* half : {&filter.first, &filter.second})
            for (std::size_t lane = 0; lane < half->size(); ++lane)
                (*half)[lane] *= gains[lane / 2];
}

bool EqSoloFilter::isSilent() const
{
    return std::ranges::all_of(filters, &Filter::isSilent);
}

template void EqSoloFilter::letThrough(std::span<const Lanes>, std::span<Lanes>, std::size_t);
template void EqSoloFilter::letThrough(std::span<const FewLanes>, std::span<FewLanes>, std::size_t);

} // namespace iconsequence
