#include "synth/mix/CompressorEffect.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.
constexpr std::size_t mostAtOnce = 32;
constexpr float nothing = 1e-3f;      // In decibels.
constexpr float loudestSound = 1e12f; // No sound gets there, also not through several compressors with all their Gain.

using Frames = std::array<float, mostAtOnce>;

/// Whether any of a track goes through.
bool isUsed(const SmoothGain& amount)
{
    return !amount.isStill() || amount.now() != 0;
}

float gainOf(float decibels)
{
    constexpr float octavesPerDecibel = 0.16609640f;
    return std::exp2(octavesPerDecibel * decibels);
}

/// The lowest, for something that is not a number. `partsInOne` is how the song counts this setting.
template <typename Setting>
void holdInRange(HeardValue& value, float partsInOne = 1)
{
    const float lowest = static_cast<float>(Setting::lowest) / partsInOne;
    const float highest = static_cast<float>(Setting::highest) / partsInOne;
    value.now = std::min(std::max(lowest, value.now), highest);
}

/// Wherever a setting comes from, a wrong one must not make the sound grow or stop for good.
HeardCompressor withinRanges(HeardCompressor compressor)
{
    holdInRange<CompressorThreshold>(compressor.threshold);
    holdInRange<CompressorRatio>(compressor.ratio, 2);
    holdInRange<CompressorAttack>(compressor.attack);
    holdInRange<CompressorRelease>(compressor.release);
    holdInRange<CompressorGain>(compressor.gain, 2);
    holdInRange<CompressorMix>(compressor.mix);
    return compressor;
}

} // namespace

CompressorEffect::CompressorEffect(double sampleRateToUse) : CompressorEffect(sampleRateToUse, fullLevel) {}

CompressorEffect::CompressorEffect(double sampleRateToUse, float levelOfZero)
    : sampleRate(sampleRateToUse)
    , moveFrames(static_cast<int>(moveSeconds * sampleRateToUse))
    , zeroDecibels(levelOfZero)
    , peak(sampleRateToUse)
{
    set(settings);
}

void CompressorEffect::follow(const HeardCompressor& compressor, const Amounts& amounts)
{
    if (compressor != settings)
        set(compressor);
    if (hasLetGo() && std::ranges::none_of(amountOf, isUsed)) // Nobody can hear a jump.
        arrive();
    moveTo(amounts);
    isIn = true;
}

void CompressorEffect::leave()
{
    isIn = false;
    moveTo({});
}

void CompressorEffect::moveTo(const Amounts& amounts)
{
    for (std::size_t track = 0; track < amounts.size(); ++track) {
        if (isNew)
            amountOf[track].jumpTo(amounts[track].now);
        else if (isIn)
            amountOf[track].follow(amounts[track], moveFrames);
        else // Also when the amount slides, because the whole way there is more than one piece of a slide.
            amountOf[track].moveTo(amounts[track].now, moveFrames);
    }
    isNew = false;
}

void CompressorEffect::arriveAtSettings()
{
    for (SmoothGain* value : {&threshold, &strength, &gain, &mix, &shareBefore})
        value->arrive();
}

void CompressorEffect::arrive()
{
    arriveAtSettings();
    for (SmoothGain& amount : amountOf)
        amount.arrive();
}

void CompressorEffect::set(const HeardCompressor& wanted)
{
    if (wanted.sidechain != settings.sidechain) {
        squashedBefore = squashNow(shareBefore.now());
        shareBefore.jumpTo(1);
        shareBefore.moveTo(0, moveFrames);
    }
    settings = wanted;
    const HeardCompressor compressor = withinRanges(wanted);
    threshold.follow(compressor.threshold, moveFrames);
    strength.follow({1 - 1 / compressor.ratio.now, compressor.ratio.slides}, moveFrames);
    gain.follow({gainOf(compressor.gain.now), compressor.gain.slides}, moveFrames);
    mix.follow({compressor.mix.now / 100, compressor.mix.slides}, moveFrames);
    // A new Attack or Release counts at once. What is squashed goes on from where it is, so nothing jumps.
    const auto restAfterFrame = [&](HeardValue milliseconds) {
        return static_cast<float>(std::exp(-1000 / (static_cast<double>(milliseconds.now) * sampleRate)));
    };
    attackStep = 1 - restAfterFrame(compressor.attack);
    releaseRest = restAfterFrame(compressor.release);
}

void CompressorEffect::letThrough(
    const TrackBlocks& tracks, Squash* shown, WatchedCompressor* watched, const Sidechains& sidechains)
{
    const std::size_t frames = tracks.front().left.size();
    for (std::size_t done = 0; done < frames; done += mostAtOnce)
        letThrough(tracks, done, std::min(mostAtOnce, frames - done), shown, watched, sidechains);
}

void CompressorEffect::letThrough(const TrackBlocks& tracks,
    std::size_t start,
    std::size_t frames,
    Squash* shown,
    WatchedCompressor* watched,
    const Sidechains& sidechains)
{
    std::array<std::size_t, trackCount> used{};
    std::size_t usedCount = 0;
    for (std::size_t track = 0; track < tracks.size(); ++track)
        if (isUsed(amountOf[track]))
            used[usedCount++] = track;
    if (usedCount == 0 && shown != nullptr)
        std::exchange(shown, nullptr)->last = 0; // It lets go, but nobody hears that.
    if (usedCount == 0 && watched != nullptr)
        std::exchange(watched, nullptr)->addSilence(frames);
    if (usedCount == 0 && isAtRest())
        return;

    std::array<Frames, trackCount> shares{};
    Frames left{};
    Frames right{};
    for (std::size_t n = 0; n < usedCount; ++n) {
        const StereoBlock& track = tracks[used[n]];
        for (std::size_t frame = 0; frame < frames; ++frame)
            shares[n][frame] = amountOf[used[n]].next();
        for (std::size_t frame = 0; frame < frames; ++frame) {
            left[frame] += shares[n][frame] * track.left[start + frame];
            right[frame] += shares[n][frame] * track.right[start + frame];
        }
    }

    std::span<const float> sidechain;
    if (hasSidechain())
        sidechain = sidechains.levelsOf(
            static_cast<std::size_t>(settings.sidechain.value() - 1), tracks.front().left.size());
    // When nothing goes through, it lets go as without a Sidechain. That can begin in the middle of these frames.
    const auto ofSidechain = [&](std::size_t frame) {
        const auto goesThrough = [frame](const Frames& share) { return share[frame] > 0; };
        const bool isAnyIn = std::ranges::any_of(std::span(shares).first(usedCount), goesThrough);
        return isAnyIn && !sidechain.empty() ? zeroDecibels * sidechain[start + frame] : 0.0f;
    };

    Frames changes{};
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const float level = std::max(std::abs(left[frame]), std::abs(right[frame]));
        changes[frame] = mix.next() * changeFor(hasSidechain() ? ofSidechain(frame) : level);
        if (shown != nullptr)
            *shown = {.most = std::max(shown->most, squashed), .last = squashed};
        if (watched != nullptr)
            watched->add({.before = measured / zeroDecibels,
                .squashed = squashed,
                .after = level * (1 + changes[frame]) / zeroDecibels});
    }
    if (std::ranges::all_of(changes, [](float change) { return change == 0; }))
        return;

    for (std::size_t n = 0; n < usedCount; ++n) {
        const StereoBlock& track = tracks[used[n]];
        for (std::size_t frame = 0; frame < frames; ++frame) {
            const float change = shares[n][frame] * changes[frame];
            track.left[start + frame] += change * track.left[start + frame];
            track.right[start + frame] += change * track.right[start + frame];
        }
    }
}

/// What a frame gets on top, as a share of itself. Exactly 0 where nothing is to be changed.
float CompressorEffect::changeFor(float level)
{
    const float less = squash(level);
    const float louder = gain.next();
    return (less == 0 ? louder : louder * gainOf(-less)) - 1;
}

/// How many decibels go away now.
float CompressorEffect::squash(float level)
{
    if (!(level < loudestSound)) // A broken sample, also one that is not a number, would turn everything down for good.
        level = 0;
    const float line = threshold.next();
    const float share = strength.next();
    if (level == 0 && isAtRest())
        return 0;

    const float loudest = peak.next(level);
    if (loudest != measured) { // It stays the same for many frames.
        measured = loudest;
        decibels = 20 * std::log10(loudest / zeroDecibels);
    }
    const float over = loudest == 0 ? 0.0f : std::max(0.0f, decibels - line);
    const float aim = share * over;
    squashed = aim > squashed ? squashed + attackStep * (aim - squashed) : aim + releaseRest * (squashed - aim);
    if (aim == 0 && squashed < nothing)
        squashed = 0;
    return squashNow(shareBefore.next());
}

void CompressorEffect::startAfresh()
{
    peak = RecentPeak(sampleRate);
    measured = squashed = 0;
    arriveAtSettings();
}

bool CompressorEffect::isAtRest() const
{
    return hasLetGo() && shareBefore.isStill();
}

void CompressorEffect::turnDown(float by)
{
    if (by > 0) // Else only the sound of another song still comes, and any sound is endlessly far above a level of 0.
        zeroDecibels *= by;
    peak.turnDown(by);
    measured = 0;
}

} // namespace iconsequence
