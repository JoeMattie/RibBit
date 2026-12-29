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
using Frames = std::array<float, mostAtOnce>;

// As for the filter of an instrument, so that the same settings sound the same.
constexpr double flatQ = 0.7071; ///< No boost at the cutoff.
constexpr double mostBoost = 28.28;
constexpr double highestCutoff = 0.45; ///< In cycles per sample.
constexpr float pi = std::numbers::pi_v<float>;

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

/// How loud these tracks are together in each frame, on the louder side. Each counts with its share.
template <typename Lanes>
Frames levelsOf(std::span<const std::size_t> tracks,
    const std::array<Lanes, mostAtOnce>& sounds,
    const std::array<Lanes, mostAtOnce>& shares)
{
    Frames left{};
    Frames right{};
    for (const std::size_t track : tracks)
        for (std::size_t frame = 0; frame < mostAtOnce; ++frame) {
            left[frame] += shares[frame][2 * track] * sounds[frame][2 * track];
            right[frame] += shares[frame][2 * track + 1] * sounds[frame][2 * track + 1];
        }
    Frames levels;
    std::ranges::transform(left, right, levels.begin(),
        [](float one, float other) { return std::max(std::abs(one), std::abs(other)); });
    return levels;
}

} // namespace

// The filter is the trapezoidal state variable filter that Andrew Simper describes in
// "Linear Trapezoidal Integrated SVF" (Cytomic, 2013), written here from its formulas. It stays stable however fast
// its settings move.

FilterEffect::FilterEffect(double sampleRateToUse, float zeroDecibels)
    : sampleRate(sampleRateToUse), moveFrames(static_cast<int>(moveSeconds * sampleRateToUse))
    , wobble(sampleRateToUse), follower(sampleRateToUse, zeroDecibels)
{
    set(settings);
}

void FilterEffect::follow(const HeardFilter& wanted, const Amounts& amounts, double stepFrames)
{
    if (wanted != settings)
        set(wanted);
    wobble.follow(settings, stepFrames);
    if (!hasTracks()) // Nobody can hear a jump.
        arrive();
    moveTo(amounts);
    isIn = true;
}

void FilterEffect::arrive()
{
    for (SmoothGain* value :
        {&tuning, &damping, &inputGain, &outputGain, &typeShares[0], &typeShares[1], &typeShares[2], &steepness})
        value->arrive();
    for (SmoothGain& amount : amountOf)
        amount.arrive();
    wobble.arrive();
    follower.arrive();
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
    steepness.moveTo(wanted.slope == TrackFilter::Slope::of24 ? 1.0f : 0.0f, moveFrames);
    follower.follow(wanted.follow);
}

bool FilterEffect::hasTracks() const
{
    return std::ranges::any_of(amountOf, isUsed);
}

bool FilterEffect::goesByPlace() const
{
    return wobble.isUsed() && hasTracks();
}

void FilterEffect::letThrough(const TrackBlocks& tracks,
    SoundToScreen screen,
    const std::optional<PlaceInPattern>& place,
    const Sidechains& sidechains)
{
    wobble.beginBlock(place);
    const std::size_t frames = tracks.front().left.size();
    SidechainSound sidechain;
    if (hasSidechain())
        sidechain = sidechains.soundOf(static_cast<std::size_t>(settings.sidechain.value() - 1), frames);
    for (std::size_t done = 0; done < frames; done += mostAtOnce) {
        const std::size_t count = std::min(mostAtOnce, frames - done);
        const SidechainSound part = sidechain.empty()
            ? sidechain
            : SidechainSound{sidechain.left.subspan(done, count), sidechain.right.subspan(done, count)};
        letThrough(tracks, place, done, count, screen, part);
    }
}

/// Goes frame by frame through all tracks together, because the processor can do the same for several values at once.
void FilterEffect::letThrough(const TrackBlocks& tracks,
    const std::optional<PlaceInPattern>& place,
    std::size_t start,
    std::size_t frames,
    SoundToScreen screen,
    SidechainSound sidechain)
{
    std::array<std::size_t, trackCount> used{};
    std::size_t usedCount = 0;
    for (std::size_t track = 0; track < tracks.size(); ++track)
        if (isUsed(amountOf[track]))
            used[usedCount++] = track;
    const bool wobbles = usedCount != 0 && wobble.isUsed();
    if (!wobbles)
        wobble.rest();
    const bool follows = usedCount != 0 && follower.isUsed();
    if (!follows)
        follower.rest();
    octavesUp = 0;
    if (usedCount == 0)
        return;
    const auto hasNoSound = [&](std::size_t track) {
        return isNothing(tracks[track].left.subspan(start, frames))
            && isNothing(tracks[track].right.subspan(start, frames));
    };
    Frames shownLeft{};
    Frames shownRight{};
    const auto show = [&] {
        screen.add(std::span(shownLeft).first(frames), std::span(shownRight).first(frames));
    };
    Frames levels{}; // What Follow goes by.
    for (std::size_t frame = 0; follows && frame < sidechain.left.size(); ++frame)
        levels[frame] =
            follower.levelOfZero() * std::max(std::abs(sidechain.left[frame]), std::abs(sidechain.right[frame]));
    const auto moveCutoff = [&](std::size_t frame) {
        const auto hasSound = [&](std::size_t track) {
            return tracks[track].left[start + frame] != 0 || tracks[track].right[start + frame] != 0;
        };
        const auto isHeard = [&] { // Only without the song. What still rings counts too.
            return !place && (std::ranges::any_of(std::span(used).first(usedCount), hasSound) || !isSilent());
        };
        octavesUp = wobbles ? wobble.next(place, static_cast<int>(start + frame), isHeard()) : 0.0f;
        if (follows)
            octavesUp += follower.next(levels[frame]);
    };
    if (isSilent() && !isMoving() && std::ranges::all_of(std::span(used).first(usedCount), hasNoSound)) {
        for (std::size_t frame = 0; (wobbles || follows) && frame < frames; ++frame)
            moveCutoff(frame); // The wave goes on in a pause, and Follow closes.
        return show(); // Silence would come out.
    }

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
    if (follows && !hasSidechain())
        levels = levelsOf(std::span(used).first(usedCount), sounds, shares);
    for (std::size_t frame = 0; frame < frames; ++frame) {
        moveCutoff(frame);
        filter(sounds[frame], shares[frame], nextTuning());
    }
    for (std::size_t n = 0; n < usedCount; ++n) {
        const std::size_t track = used[n];
        const std::span<float> left = tracks[track].left.subspan(start, frames);
        const std::span<float> right = tracks[track].right.subspan(start, frames);
        for (std::size_t frame = 0; screen.isWatched() && frame < frames; ++frame) {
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

float FilterEffect::nextTuning()
{
    const float g = tuning.isStill() ? settledTuning : std::exp2(tuning.next());
    return octavesUp == 0 ? g : std::tan(pi * movedCutoff(g));
}

/// Where Wobble and Follow bring the cutoff from this tuning, in cycles per sample.
float FilterEffect::movedCutoff(float g) const
{
    const auto rate = static_cast<float>(sampleRate);
    const float highest = std::min(static_cast<float>(Cutoff::highest) / rate, static_cast<float>(highestCutoff));
    return std::clamp(std::atan(g) / pi * std::exp2(octavesUp), static_cast<float>(Cutoff::lowest) / rate, highest);
}

float FilterEffect::cutoffNow() const
{
    if (hasLeft())
        return 0;
    const float g = tuning.isStill() ? settledTuning : std::exp2(tuning.now());
    return static_cast<float>(sampleRate) * movedCutoff(g);
}

/// One frame. `g` is the tuning.
void FilterEffect::filter(Lanes& sounds, const Lanes& shares, float g)
{
    const float k = damping.next();
    const float gain = inputGain.next();
    const float louder = outputGain.next();
    const float open = 1 / (1 + g * (g + k));
    const float lowShare = typeShares[0].next();
    const float bandShare = typeShares[1].next();
    const float highShare = typeShares[2].next();
    if (isUsed(steepness))
        return filterTwice(sounds, shares, g, k, {gain, louder, lowShare, bandShare, highShare}, steepness.next());

    auto& [first, second] = memory;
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

/// The same with 24 dB per octave, or on the way there or back. `steep` is how much of the second filter is heard.
void FilterEffect::filterTwice(
    Lanes& sounds, const Lanes& shares, float g, float k, const Outputs& outputs, float steep)
{
    const DampingOfTwo both(k);
    const float firstK = std::lerp(k, both.first, steep);
    const float firstOpen = 1 / (1 + g * (g + firstK));
    const float secondOpen = 1 / (1 + g * (g + both.second));
    // The processor does several lanes at once only with copies, because nothing else can overlap with them.
    Memory once = memory, twice = memoryOfSecond;
    Lanes heard = sounds;
    for (std::size_t lane = 0; lane < heard.size(); ++lane) {
        const auto next = [&](float in, Memory& held, float damped, float open) {
            const float band = open * (held.first[lane] + g * (in - held.second[lane]));
            const float low = held.second[lane] + g * band;
            const float high = in - damped * band - low;
            held.first[lane] = 2 * band - held.first[lane];
            held.second[lane] = 2 * low - held.second[lane];
            return low * outputs.low + band * outputs.band + high * outputs.high;
        };
        const float driven = outputs.before * heard[lane];
        const float gentle = next(driven, once, firstK, firstOpen);
        const float steeper = next(gentle, twice, both.second, secondOpen);
        const float filtered = outputs.after * (gentle + steep * (steeper - gentle));
        heard[lane] += shares[lane] * (filtered - heard[lane]);

        // As in filter().
        const float heldOnce = std::max(std::abs(once.first[lane]), std::abs(once.second[lane]));
        const float heldTwice = std::max(std::abs(twice.first[lane]), std::abs(twice.second[lane]));
        const float loudest = std::max(std::max(std::abs(driven), heldOnce), heldTwice);
        const bool goesOn = shares[lane] != 0 && outputs.after * loudest >= silence;
        const bool goesOnTwice = goesOn && steep != 0;
        once.first[lane] = goesOn ? once.first[lane] : 0.0f;
        once.second[lane] = goesOn ? once.second[lane] : 0.0f;
        twice.first[lane] = goesOnTwice ? twice.first[lane] : 0.0f;
        twice.second[lane] = goesOnTwice ? twice.second[lane] : 0.0f;
    }
    sounds = heard;
    memory = once;
    memoryOfSecond = twice;
}

bool FilterEffect::isMoving() const
{
    const auto isStill = [](const SmoothGain& value) { return value.isStill(); };
    return !(tuning.isStill() && damping.isStill() && inputGain.isStill() && outputGain.isStill() && steepness.isStill()
        && std::ranges::all_of(typeShares, isStill) && std::ranges::all_of(amountOf, isStill));
}

void FilterEffect::turnDown(const std::array<float, trackCount>& gains, float gain)
{
    follower.turnDown(gain);
    for (Lanes* half : {&memory.first, &memory.second, &memoryOfSecond.first, &memoryOfSecond.second})
        for (std::size_t lane = 0; lane < half->size(); ++lane)
            (*half)[lane] *= gains[lane / 2];
}

bool FilterEffect::isSilent() const
{
    const auto holdsNothing = [](const Memory& held) {
        const auto isZero = [](float value) { return value == 0; };
        return std::ranges::all_of(held.first, isZero) && std::ranges::all_of(held.second, isZero);
    };
    return holdsNothing(memory) && holdsNothing(memoryOfSecond);
}

bool FilterEffect::isAtRest() const
{
    const bool wobbles = wobble.isUsed() && !wobble.isAtRest();
    return isSilent() && (!hasTracks() || (!wobbles && follower.isAtRest()));
}

} // namespace iconsequence
