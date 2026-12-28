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
        .q = heldWithin(band.q, EqQ::lowest / 10.0f, EqQ::highest / 10.0f)};
}

/// A shelf and a pass lift the tones at their edge by about Q.
float mostLiftOf(const HeardEqBand& band)
{
    const float ofGain = band.type == EqBand::Type::pass ? 1.0f : std::pow(10.0f, band.gain.now / 20);
    const float ofEdge = band.type == EqBand::Type::bell ? 1.0f : band.q.now;
    return std::max(ofGain, 1.0f) * std::max(ofEdge, 1.0f);
}

} // namespace

// The filter is the trapezoidal state variable filter that Andrew Simper describes in "Linear Trapezoidal Integrated
// SVF" (Cytomic, 2013), written here from its formulas. It stays stable however fast its settings move.

EqBandFilter::EqBandFilter(int bandNumber, double sampleRateToUse)
    : number(bandNumber)
    , sampleRate(sampleRateToUse)
    , stepsOfMove(std::max(1, static_cast<int>(moveSeconds * sampleRateToUse / framesInStep)))
{
    change.jumpTo(1);
    follow(asHeard(Eq{}).bands[static_cast<std::size_t>(bandNumber)], true);
}

void EqBandFilter::follow(const HeardEqBand& asked, bool atOnce)
{
    const HeardEqBand wanted = heldWithin(asked);
    if (wanted != settings) {
        if (shapeOf(wanted.type, number) != shapeOf(settings.type, number)) {
            typeBefore = end;
            change.jumpTo(0);
            change.moveTo(1, stepsOfMove);
        }
        settings = wanted;
        lift = mostLiftOf(settings);
        const auto go = [this](SmoothGain& value, float target, bool slides) {
            if (slides)
                value.followTo(target, stepsOfSlide);
            else
                value.moveTo(target, stepsOfMove);
        };
        go(tuning, std::log2(wanted.frequency.now), wanted.frequency.slides);
        go(gain, wanted.gain.now, wanted.gain.slides);
        go(width, std::log2(wanted.q.now), wanted.q.slides);
    }
    if (atOnce)
        arrive();
}

bool EqBandFilter::isStill() const
{
    return tuning.isStill() && gain.isStill() && width.isStill() && change.isStill();
}

void EqBandFilter::arrive()
{
    if (!moves && isStill())
        return;
    for (SmoothGain* value : {&tuning, &gain, &width, &change})
        value->arrive();
    begin = end = design(tuning.now(), gain.now(), width.now());
    moves = wasCut = false;
    works = changesSound();
}

/// At 0 dB, a bell and a shelf leave every sound as it is, wherever they stand.
bool EqBandFilter::changesSound() const
{
    const EqShape shape = shapeOf(settings.type, number);
    const bool isPass = shape == EqShape::highPass || shape == EqShape::lowPass;
    return isPass || !change.isStill() || !gain.isStill() || gain.now() != 0;
}

EqCoefficients EqBandFilter::design(double octaves, double decibels, double octavesOfQ) const
{
    return designEqBand(
        shapeOf(settings.type, number), std::exp2(octaves), decibels, std::exp2(octavesOfQ), sampleRate);
}

void EqBandFilter::cutStep(std::size_t frames)
{
    if (!moves)
        return;
    end = begin.towards(end, static_cast<float>(frames) / static_cast<float>(framesInStep));
    wasCut = true;
}

void EqBandFilter::beginStep(const Lanes& isUsed, const Lanes& loudestBefore, float liftAfter)
{
    begin = end;
    moves = std::exchange(wasCut, false) || !isStill();
    works = changesSound();
    if (moves) {
        end = design(tuning.next(), gain.next(), width.next());
        if (const float share = change.next(); share < 1) // At 1, the sum could miss the end by a last bit for ever.
            end = typeBefore.towards(end, share);
    }
    forgetSilence(isUsed, loudestBefore, liftAfter);
}

/// The rest of a sound that has ended would never end by itself. What a band at 0 dB or a track that goes past it still
/// remembers would be heard much later, when they are used again. One broken sample must not stay either.
void EqBandFilter::forgetSilence(const Lanes& isUsed, const Lanes& loudestBefore, float liftAfter)
{
    const float ownLift = std::max(1.0f, std::abs(end.bandShare) + std::abs(end.lowShare));
    const float limit = silence / (ownLift * liftAfter);
    for (std::size_t lane = 0; lane < first.size(); ++lane) {
        const float rest = std::abs(first[lane]) + std::abs(second[lane]);
        const bool isHeard = loudestBefore[lane] >= limit || rest >= limit;
        const bool goesOn = works && isUsed[lane] != 0 && isHeard && rest <= mostKept; // Not for NaN.
        first[lane] = goesOn ? first[lane] : 0.0f;
        second[lane] = goesOn ? second[lane] : 0.0f;
    }
}

void EqBandFilter::letThrough(std::span<Lanes> frames, std::size_t firstFrame)
{
    for (std::size_t frame = 0; frame < frames.size(); ++frame) {
        const float share = static_cast<float>(firstFrame + frame + 1) / static_cast<float>(framesInStep);
        const EqCoefficients now = moves ? begin.towards(end, share) : end;
        const float open = 1 / (1 + now.tuning * (now.tuning + now.damping));
        const float opened = now.tuning * open;
        const float openedTwice = now.tuning * opened;

        Lanes& sounds = frames[frame];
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

void EqBandFilter::turnDown(const std::array<float, trackCount>& gains)
{
    for (Lanes* half : {&first, &second})
        for (std::size_t lane = 0; lane < half->size(); ++lane)
            (*half)[lane] *= gains[lane / 2];
}

bool EqBandFilter::isSilent() const
{
    const auto isNothing = [](float value) { return value == 0; };
    return std::ranges::all_of(first, isNothing) && std::ranges::all_of(second, isNothing);
}

} // namespace iconsequence
