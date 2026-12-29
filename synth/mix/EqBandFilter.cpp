#include "synth/mix/EqBandFilter.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.
constexpr int stepsOfSlide = framesPerSlide / static_cast<int>(EqBandFilter::framesInStep);

constexpr float silence = 1e-5f; // -100 dB.
constexpr float mostKept = 1e6f; ///< No sound gets there.

/// Automation works its values out, and none of them may break the filter. NaN counts as the lowest one.
HeardValue heldWithin(HeardValue value, float lowest, float highest)
{
    value.now = value.now >= lowest ? std::min(value.now, highest) : lowest;
    return value;
}

HeardEqBand heldWithin(const HeardEqBand& band)
{
    return {.type = band.type,
        .frequency = heldWithin(band.frequency, EqFrequency::lowest, EqFrequency::highest),
        .gain = heldWithin(band.gain, EqGain::lowest / 2.0f, EqGain::highest / 2.0f),
        .q = heldWithin(band.q, EqQ::lowest / 10.0f, EqQ::highest / 10.0f),
        // What nobody hears sets nothing in motion.
        .slope = hasSlope(band.type) ? band.slope : EqBand::Slope::of12,
        .shift = hasShift(band.type) ? heldWithin(band.shift, -1, 1) : HeardValue{}};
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
    : sampleRate(sampleRateToUse)
    , stepsOfMove(std::max(1, static_cast<int>(moveSeconds * sampleRateToUse / framesInStep)))
{
    change.jumpTo(1);
    follow(asHeard(Eq{}).bands[static_cast<std::size_t>(bandNumber)], true);
}

void EqBandFilter::follow(const HeardEqBand& asked, bool atOnce)
{
    const HeardEqBand wanted = heldWithin(asked);
    if (wanted != settings) {
        const bool isUnheard = settings.type == EqBand::Type::off && change.isStill(); // So nobody can hear a jump.
        const bool areOtherFilters = wanted.type != settings.type || wanted.slope != settings.slope;
        if (areOtherFilters) {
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

void EqBandFilter::arrive()
{
    if (!moves && isStill())
        return;
    for (SmoothGain* value : {&tuning, &gain, &width, &shift, &change})
        value->arrive();
    goTo(design(tuning.now(), gain.now(), width.now(), shift.now()), 1);
    for (Filter& filter : filters)
        filter.begin = filter.end;
    moves = wasCut = false;
    countNow = changesSound() ? filtersInUse() : 0;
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

void EqBandFilter::cutStep(std::size_t frames)
{
    if (!moves)
        return;
    for (Filter& filter : filters)
        filter.end = filter.begin.towards(filter.end, static_cast<float>(frames) / static_cast<float>(framesInStep));
    wasCut = true;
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
    // What an unused filter still remembers would be heard much later, when it is used again.
    for (std::size_t number = countNow; number < filters.size(); ++number)
        filters[number].forget();
    for (std::size_t number = countNow; number-- > 0;) {
        filters[number].forgetSilence(isUsed, loudestBefore, liftAfter, laneCount);
        liftAfter *= filters[number].end.mostLift();
    }
}

template <typename Frame>
void EqBandFilter::letThrough(std::span<Frame> frames, std::size_t firstFrame)
{
    for (std::size_t number = 0; number < countNow; ++number)
        filters[number].letThrough(frames, firstFrame, moves);
}

/// The rest of a sound that has ended would never end by itself. What a track that goes past it still remembers would be
/// heard much later, when it goes through again. One broken sample must not stay either.
void EqBandFilter::Filter::forgetSilence(
    const Lanes& isUsed, const Lanes& loudestBefore, float liftAfter, std::size_t laneCount)
{
    const float ownLift = std::max(1.0f, std::abs(end.bandShare) + std::abs(end.lowShare));
    const float limit = silence / (ownLift * liftAfter);
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        const float rest = std::abs(first[lane]) + std::abs(second[lane]);
        const bool isHeard = loudestBefore[lane] >= limit || rest >= limit;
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

void EqBandFilter::turnDown(const std::array<float, trackCount>& gains)
{
    for (Filter& filter : filters)
        for (Lanes* half : {&filter.first, &filter.second})
            for (std::size_t lane = 0; lane < half->size(); ++lane)
                (*half)[lane] *= gains[lane / 2];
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

template void EqBandFilter::letThrough(std::span<Lanes>, std::size_t);
template void EqBandFilter::letThrough(std::span<FewLanes>, std::size_t);

} // namespace iconsequence
