#include "synth/mix/FilterEffect.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.
constexpr float silence = 1e-5f;     // -100 dB.
constexpr std::size_t mostAtOnce = 32;

// As for the filter of an instrument, so that the same settings sound the same.
constexpr double flatQ = 0.7071; ///< No boost at the cutoff.
constexpr double mostBoost = 28.28;
constexpr double highestCutoff = 0.45; ///< In cycles per sample.

/// Whether any of a track goes through.
bool isUsed(const SmoothGain& amount)
{
    return !amount.isStill() || amount.now() != 0;
}

/// Looks at every sample, because the processor can then look at several at once.
bool isNothing(std::span<const float> sound)
{
    bool isAnything = false;
    for (const float sample : sound)
        isAnything |= sample != 0;
    return !isAnything;
}

} // namespace

// The filter is the trapezoidal state variable filter that Andrew Simper describes in
// "Linear Trapezoidal Integrated SVF" (Cytomic, 2013), written here from its formulas. It stays stable however fast
// its settings move.

FilterEffect::FilterEffect(double sampleRateToUse)
    : sampleRate(sampleRateToUse), moveFrames(static_cast<int>(moveSeconds * sampleRateToUse))
{
    set(settings);
}

void FilterEffect::follow(const HeardFilter& wanted, const Amounts& amounts)
{
    if (wanted != settings)
        set(wanted);
    if (std::ranges::none_of(amountOf, isUsed)) // Nobody can hear a jump.
        arrive();
    moveTo(amounts);
    isIn = true;
}

void FilterEffect::arrive()
{
    for (SmoothGain* value :
        {&tuning, &damping, &inputGain, &outputGain, &typeShares[0], &typeShares[1], &typeShares[2]})
        value->arrive();
    for (SmoothGain& amount : amountOf)
        amount.arrive();
}

void FilterEffect::leave()
{
    moveTo({});
    isIn = false;
}

void FilterEffect::moveTo(const Amounts& amounts)
{
    for (std::size_t track = 0; track < amounts.size(); ++track) {
        if (isNew)
            amountOf[track].jumpTo(amounts[track].now);
        else
            amountOf[track].follow({amounts[track].now, amounts[track].slides && isIn}, moveFrames);
    }
    isNew = false;
}

void FilterEffect::set(const HeardFilter& wanted)
{
    settings = wanted;
    const double cutoff = std::min(static_cast<double>(wanted.cutoff.now) / sampleRate, highestCutoff);
    const auto octaves = static_cast<float>(std::log2(std::tan(std::numbers::pi * cutoff)));
    const double q = flatQ * std::pow(mostBoost, static_cast<double>(wanted.resonance.now) / Resonance::highest);
    tuning.follow({octaves, wanted.cutoff.slides}, moveFrames);
    settledTuning = std::exp2(octaves);
    damping.follow({static_cast<float>(1 / q), wanted.resonance.slides}, moveFrames);
    inputGain.follow({static_cast<float>(std::sqrt(flatQ / q)), wanted.resonance.slides}, moveFrames);
    const HeardValue decibels = withinRange<FilterGain>(wanted.gain, 2);
    outputGain.follow({std::pow(10.0f, decibels.now / 20), decibels.slides}, moveFrames);
    for (std::size_t type = 0; type < typeShares.size(); ++type)
        typeShares[type].moveTo(type == static_cast<std::size_t>(wanted.type) ? 1.0f : 0.0f, moveFrames);
}

void FilterEffect::letThrough(const TrackBlocks& tracks, WatchedSound* watched)
{
    const std::size_t frames = tracks.front().left.size();
    for (std::size_t done = 0; done < frames; done += mostAtOnce)
        letThrough(tracks, done, std::min(mostAtOnce, frames - done), watched);
}

/// Goes frame by frame through all tracks together, because the processor can do the same for several values at once.
void FilterEffect::letThrough(
    const TrackBlocks& tracks, std::size_t start, std::size_t frames, WatchedSound* watched)
{
    std::array<std::size_t, trackCount> used{};
    std::size_t usedCount = 0;
    for (std::size_t track = 0; track < tracks.size(); ++track)
        if (isUsed(amountOf[track]))
            used[usedCount++] = track;
    if (usedCount == 0)
        return;
    const auto hasNoSound = [&](std::size_t track) {
        return isNothing(tracks[track].left.subspan(start, frames))
            && isNothing(tracks[track].right.subspan(start, frames));
    };
    std::array<float, mostAtOnce> shownLeft{};
    std::array<float, mostAtOnce> shownRight{};
    const auto show = [&] {
        if (watched != nullptr)
            watched->add(std::span(shownLeft).first(frames), std::span(shownRight).first(frames));
    };
    if (isSilent() && !isMoving() && std::ranges::all_of(std::span(used).first(usedCount), hasNoSound))
        return show(); // Silence would come out.

    std::array<Lanes, mostAtOnce> sounds{};
    std::array<Lanes, mostAtOnce> shares{};
    for (std::size_t n = 0; n < usedCount; ++n) {
        const std::size_t track = used[n];
        for (std::size_t frame = 0; frame < frames; ++frame) {
            sounds[frame][2 * track] = tracks[track].left[start + frame];
            sounds[frame][2 * track + 1] = tracks[track].right[start + frame];
            shares[frame][2 * track] = shares[frame][2 * track + 1] = amountOf[track].next();
        }
    }
    for (std::size_t frame = 0; frame < frames; ++frame)
        filter(sounds[frame], shares[frame]);
    for (std::size_t n = 0; n < usedCount; ++n) {
        const std::size_t track = used[n];
        const std::span<float> left = tracks[track].left.subspan(start, frames);
        const std::span<float> right = tracks[track].right.subspan(start, frames);
        for (std::size_t frame = 0; watched != nullptr && frame < frames; ++frame) {
            const float past = 1 - shares[frame][2 * track]; // This part has not gone through, so it is not shown.
            shownLeft[frame] += sounds[frame][2 * track] - past * left[frame];
            shownRight[frame] += sounds[frame][2 * track + 1] - past * right[frame];
        }
        for (std::size_t frame = 0; frame < frames; ++frame) {
            left[frame] = sounds[frame][2 * track];
            right[frame] = sounds[frame][2 * track + 1];
        }
    }
    show();
}

/// One frame.
void FilterEffect::filter(Lanes& sounds, const Lanes& shares)
{
    const float g = tuning.isStill() ? settledTuning : std::exp2(tuning.next());
    const float k = damping.next();
    const float gain = inputGain.next();
    const float louder = outputGain.next();
    const float open = 1 / (1 + g * (g + k));
    const float lowShare = typeShares[0].next();
    const float bandShare = typeShares[1].next();
    const float highShare = typeShares[2].next();

    for (std::size_t lane = 0; lane < sounds.size(); ++lane) {
        const float driven = gain * sounds[lane];
        const float band = open * (first[lane] + g * (driven - second[lane]));
        const float low = second[lane] + g * band;
        const float high = driven - k * band - low;
        const float filtered = louder * (low * lowShare + band * bandShare + high * highShare);
        sounds[lane] += shares[lane] * (filtered - sounds[lane]);

        // The rest of a sound that has ended is too quiet to hear, and a track that goes past leaves nothing behind.
        const float nextFirst = 2 * band - first[lane];
        const float nextSecond = 2 * low - second[lane];
        const float loudest = std::max(std::max(std::abs(driven), std::abs(nextFirst)), std::abs(nextSecond));
        const bool goesOn = shares[lane] != 0 && louder * loudest >= silence;
        first[lane] = goesOn ? nextFirst : 0.0f;
        second[lane] = goesOn ? nextSecond : 0.0f;
    }
}

bool FilterEffect::isMoving() const
{
    const auto isStill = [](const SmoothGain& value) { return value.isStill(); };
    return !(tuning.isStill() && damping.isStill() && inputGain.isStill() && outputGain.isStill()
        && std::ranges::all_of(typeShares, isStill) && std::ranges::all_of(amountOf, isStill));
}

void FilterEffect::turnDown(const std::array<float, trackCount>& gains)
{
    for (Lanes* half : {&first, &second})
        for (std::size_t lane = 0; lane < half->size(); ++lane)
            (*half)[lane] *= gains[lane / 2];
}

bool FilterEffect::isSilent() const
{
    const auto isNothing = [](float value) { return value == 0; };
    return std::ranges::all_of(first, isNothing) && std::ranges::all_of(second, isNothing);
}

} // namespace iconsequence
