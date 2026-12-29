#include "synth/mix/CompressorEffect.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <utility>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.
constexpr std::size_t mostAtOnce = 32;
constexpr float nothing = 1e-3f; // In decibels.
constexpr float autoGainShare = 0.5f; // Half of |Threshold| * (1 - 1 / Ratio) dB (+9 dB at -24 dB, 4:1).
constexpr float butterworthDamping = std::numbers::sqrt2_v<float>; // 12 dB/oct high-pass with no resonance bump.
constexpr double highestCutoff = 0.45; // In cycles per sample.
constexpr float hpSilence = 1e-7f;     // -140 dB below 0 dB, to flush the detector high-pass tail to 0.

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

float bassCutTuningOctaves(float hertz, double sampleRate)
{
    const double cutoff = std::min(static_cast<double>(hertz) / sampleRate, highestCutoff);
    return static_cast<float>(std::log2(std::tan(std::numbers::pi * cutoff)));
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
    if (compressor.bassCut.now > 0)
        holdInRange<CompressorBassCut>(compressor.bassCut);
    else
        compressor.bassCut.now = 0;
    return compressor;
}

} // namespace

CompressorEffect::CompressorEffect(double sampleRateToUse) : CompressorEffect(sampleRateToUse, fullLevel) {}

CompressorEffect::CompressorEffect(double sampleRateToUse, float levelOfZero)
    : sampleRate(sampleRateToUse)
    , moveFrames(static_cast<int>(moveSeconds * sampleRateToUse))
    , loudness(sampleRateToUse, levelOfZero)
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
    for (SmoothGain* value :
        {&threshold, &strength, &gain, &autoGain, &mix, &bassCutShare, &bassCutOctaves, &shareBefore})
        value->arrive();
    if (!isBassCutUsed())
        clearHp();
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
        clearHp();
    }
    settings = wanted;
    const HeardCompressor compressor = withinRanges(wanted);
    threshold.follow(compressor.threshold, moveFrames);
    strength.follow({1 - 1 / compressor.ratio.now, compressor.ratio.slides}, moveFrames);
    gain.follow({gainOf(compressor.gain.now), compressor.gain.slides}, moveFrames);
    autoGain.moveTo(compressor.autoGain ? autoGainShare : 0.0f, moveFrames);
    mix.follow({compressor.mix.now / 100, compressor.mix.slides}, moveFrames);
    if (compressor.bassCut.now > 0) {
        const float octaves = bassCutTuningOctaves(compressor.bassCut.now, sampleRate);
        if (isBassCutUsed())
            bassCutOctaves.follow({octaves, compressor.bassCut.slides}, moveFrames);
        else {
            bassCutOctaves.jumpTo(octaves);
            clearHp();
        }
        settledBassCutG = std::exp2(octaves);
        bassCutShare.moveTo(1.0f, moveFrames);
    } else {
        bassCutShare.moveTo(0.0f, moveFrames);
    }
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

    Frames changes{};
    const bool cutBass = isBassCutUsed();
    if (!cutBass && !hasSidechain()) {
        for (std::size_t frame = 0; frame < frames; ++frame) {
            const float level = std::max(std::abs(left[frame]), std::abs(right[frame]));
            changes[frame] = mix.next() * changeFor(level);
            if (shown != nullptr)
                *shown = {.most = std::max(shown->most, squashed), .last = squashed};
            if (watched != nullptr)
                watched->add({.before = loudness.share(),
                    .squashed = squashed,
                    .after = level * (1 + changes[frame]) / loudness.levelOfZero()});
        }
    } else {
        SidechainSound sidechain;
        if (hasSidechain())
            sidechain = sidechains.soundOf(
                static_cast<std::size_t>(settings.sidechain.value() - 1), tracks.front().left.size());
        // When nothing goes through, it lets go as without a Sidechain. That can begin in the middle of these frames.
        const auto hasAnyIn = [&](std::size_t frame) {
            const auto goesThrough = [frame](const Frames& share) { return share[frame] > 0; };
            return std::ranges::any_of(std::span(shares).first(usedCount), goesThrough);
        };
        for (std::size_t frame = 0; frame < frames; ++frame) {
            const float level = std::max(std::abs(left[frame]), std::abs(right[frame]));
            float detLeft = left[frame];
            float detRight = right[frame];
            if (hasSidechain()) {
                if (hasAnyIn(frame) && !sidechain.empty()) {
                    detLeft = loudness.levelOfZero() * sidechain.left[start + frame];
                    detRight = loudness.levelOfZero() * sidechain.right[start + frame];
                } else {
                    detLeft = detRight = 0;
                }
            }
            const float detector = cutBass ? highPassedLevel(detLeft, detRight)
                                           : std::max(std::abs(detLeft), std::abs(detRight));
            changes[frame] = mix.next() * changeFor(detector);
            if (shown != nullptr)
                *shown = {.most = std::max(shown->most, squashed), .last = squashed};
            if (watched != nullptr)
                watched->add({.before = loudness.share(),
                    .squashed = squashed,
                    .after = level * (1 + changes[frame]) / loudness.levelOfZero()});
        }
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

/// Detector level after the 12 dB/oct high-pass filter (Cytomic trapezoidal SVF, Butterworth Q).
float CompressorEffect::highPassedLevel(float detLeft, float detRight)
{
    if (!isBassCutUsed())
        return std::max(std::abs(detLeft), std::abs(detRight));
    const float g = bassCutOctaves.isStill() ? settledBassCutG : std::exp2(bassCutOctaves.next());
    const float share = bassCutShare.next();
    if (detLeft == 0 && detRight == 0 && isHpSilent())
        return 0;
    const float open = 1 / (1 + g * (g + butterworthDamping));
    const float silenceLimit = hpSilence * loudness.levelOfZero();
    const auto step = [&](std::size_t side, float incoming) {
        const float x = std::isfinite(incoming) ? incoming : 0.0f;
        const float band = open * (hpFirst[side] + g * (x - hpSecond[side]));
        const float low = hpSecond[side] + g * band;
        const float high = x - butterworthDamping * band - low;
        const float nextFirst = 2 * band - hpFirst[side];
        const float nextSecond = 2 * low - hpSecond[side];
        const float loudest = std::max(std::max(std::abs(x), std::abs(nextFirst)), std::abs(nextSecond));
        const bool goesOn = std::isfinite(loudest) && loudest >= silenceLimit;
        hpFirst[side] = goesOn ? nextFirst : 0.0f;
        hpSecond[side] = goesOn ? nextSecond : 0.0f;
        return high;
    };
    const float hpLevel = std::max(std::abs(step(0, detLeft)), std::abs(step(1, detRight)));
    if (!isBassCutUsed())
        clearHp();
    if (share == 1.0f)
        return hpLevel;
    const float rawLevel = std::max(std::abs(detLeft), std::abs(detRight));
    return rawLevel + share * (hpLevel - rawLevel);
}

/// What a frame gets on top, as a share of itself. Exactly 0 where nothing is to be changed.
float CompressorEffect::changeFor(float level)
{
    const float less = squash(level);
    const float louder = gain.next();
    const float autoDb = isAutoGainUsed() ? -threshold.now() * strength.now() * autoGain.next() : 0.0f;
    const float net = autoDb - less;
    return (net == 0 ? louder : louder * gainOf(net)) - 1;
}

/// How many decibels go away now.
float CompressorEffect::squash(float level)
{
    const float line = threshold.next();
    const float share = strength.next();
    if (level == 0 && isAtRest())
        return 0;

    loudness.add(level);
    const float over = std::max(0.0f, loudness.decibels() - line);
    const float aim = share * over;
    squashed = aim > squashed ? squashed + attackStep * (aim - squashed) : aim + releaseRest * (squashed - aim);
    if (aim == 0 && squashed < nothing)
        squashed = 0;
    return squashNow(shareBefore.next());
}

void CompressorEffect::startAfresh()
{
    loudness.forget();
    clearHp();
    squashed = 0;
    arriveAtSettings();
}

bool CompressorEffect::isAtRest() const
{
    return hasLetGo() && shareBefore.isStill();
}

void CompressorEffect::turnDown(float by)
{
    loudness.turnDown(by);
    for (float& sample : hpFirst)
        sample *= by;
    for (float& sample : hpSecond)
        sample *= by;
}

} // namespace iconsequence
