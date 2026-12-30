#include "synth/mix/MaximizerEffect.h"

#include "synth/mix/Limiter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <utility>

namespace iconsequence {

namespace {

constexpr double lookAheadSeconds = 0.003;
constexpr std::size_t holdMilliseconds = 20;
constexpr double moveSeconds = 0.02;  // As for a fader.
constexpr double powerTimeSeconds = 0.4;
constexpr double matchSmoothSeconds = 0.05;
constexpr double compareFloorLow = 1e-6;  // -60 dBFS stereo mean-square.
constexpr double compareFloorHigh = 1e-5; // -50 dBFS stereo mean-square.
constexpr double maxCompareGain = 15.848931924611133; // +24 dB.
constexpr double minCompareGain = 0.06309573444801933; // -24 dB.
constexpr double safetyKnee = 0.90;
constexpr double safetyHeadroom = 0.10;
constexpr double tinyPower = 1e-30;
constexpr float loudestSound = 1e12f; // No sound gets there.
constexpr double nothing = 1e5;       // Of all that can be held back. It is less than 0.001 dB.

double softCeiling(double sample) noexcept
{
    const double mag = std::abs(sample);
    if (mag <= safetyKnee)
        return sample;
    const double limited = safetyKnee + safetyHeadroom * std::tanh((mag - safetyKnee) / safetyHeadroom);
    return sample < 0 ? -limited : limited;
}

HeardValue gainOf(HeardValue decibels)
{
    return {std::pow(10.0f, decibels.now / 20), decibels.slides};
}

/// One broken sample would hold back all that comes after it.
void clean(std::span<float> sound)
{
    for (float& sample : sound)
        if (!(std::abs(sample) < loudestSound)) // Also true for something that is not a number.
            sample = 0;
}

} // namespace

int MaximizerEffect::delayFrames(double sampleRate)
{
    return std::max(PeaksBetween::lateBy, static_cast<int>(std::lround(lookAheadSeconds * sampleRate)));
}

// The peak on the way to the next sample is known only lateBy frames after a sample. So the average begins there.
MaximizerEffect::MaximizerEffect(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , moveFrames(static_cast<int>(moveSeconds * sampleRateToUse))
    , powerAlpha(1.0 - std::exp(-1.0 / (powerTimeSeconds * std::max(sampleRateToUse, 1.0))))
    , matchAlpha(1.0 - std::exp(-1.0 / (matchSmoothSeconds * std::max(sampleRateToUse, 1.0))))
    , lufsMeter(sampleRateToUse)
    , waiting(static_cast<std::size_t>(delayFrames(sampleRateToUse)))
    , silentFrames(waiting.size())
    , peak(sampleRateToUse, holdMilliseconds)
    , recent(waiting.size() - PeaksBetween::lateBy + 1)
{
    set(settings);
}

void MaximizerEffect::follow(const HeardMaximizer& maximizer)
{
    if (maximizer.loudness != settings.loudness || maximizer.ceiling != settings.ceiling
        || maximizer.release != settings.release)
        set(maximizer);
    else
        settings = maximizer;
    moveInside(maximizer.isOn ? 1.0f : 0.0f);
    moveCompare(maximizer.isOn && maximizer.compare ? 1.0f : 0.0f);
}

void MaximizerEffect::moveInside(float target)
{
    if (target == inside.target())
        return;
    inside.moveTo(target, moveFrames);
    if (peak.isNothing()) // Nobody can hear a jump.
        inside.arrive();
}

void MaximizerEffect::moveCompare(float target)
{
    if (target == compareMix.target())
        return;
    if (target > 0.0f && compareMix.now() == 0.0f && compareMix.isStill())
        matchGain = targetMatchGain();
    compareMix.moveTo(target, moveFrames);
    if (peak.isNothing() && isSilent())
        compareMix.arrive();
}

double MaximizerEffect::targetMatchGain() const noexcept
{
    if (dryPower <= compareFloorLow)
        return 1.0;
    const double raw = std::sqrt(wetPower / dryPower);
    const double clamped = std::clamp(raw, minCompareGain, maxCompareGain);
    if (dryPower >= compareFloorHigh)
        return clamped;
    const double blend = (dryPower - compareFloorLow) / (compareFloorHigh - compareFloorLow);
    return 1.0 + blend * (clamped - 1.0);
}

void MaximizerEffect::set(const HeardMaximizer& wanted)
{
    settings = wanted;
    HeardValue highest = gainOf(withinRange<MaximizerCeiling>(wanted.ceiling, 2));
    highest.now = std::min(highest.now, Limiter::ceiling); // Not a hair above it, or the limiter would begin.
    ceiling.follow(highest, moveFrames);
    loudness.follow(gainOf(withinRange<MaximizerLoudness>(wanted.loudness, 2)), moveFrames);
    if (peak.isNothing()) {
        loudness.arrive();
        ceiling.arrive();
    }
    // A new Release counts at once. What is held back goes on from where it is, so nothing jumps.
    const double milliseconds = static_cast<double>(withinRange<MaximizerRelease>(wanted.release).now);
    releaseRest = std::exp(-1000 / (milliseconds * sampleRate));
}

void MaximizerEffect::letThrough(StereoBlock sound, Squash* shown, float* lufs)
{
    constexpr int most = static_cast<int>(PeaksBetween::mostAtOnce);
    for (int done = 0; done < sound.frames(); done += most)
        letThroughAtOnce(sound.part(done, std::min(most, sound.frames() - done)), shown, lufs);
}

void MaximizerEffect::letThroughAtOnce(StereoBlock sound, Squash* shown, float* lufsOut)
{
    clean(sound.left);
    clean(sound.right);
    std::array<float, PeaksBetween::mostAtOnce> levels{};
    const std::span<float> used = std::span(levels).first(sound.left.size());
    betweenLeft.raise(used, sound.left);
    betweenRight.raise(used, sound.right);

    const bool compareActive = compareMix.now() > 0.0f || !compareMix.isStill();
    double lowest = 1;
    for (std::size_t frame = 0; frame < used.size(); ++frame) {
        float& left = sound.left[frame];
        float& right = sound.right[frame];
        const Waiting newest{left, right, loudness.next(), ceiling.next()};
        silentFrames = left == 0 && right == 0 ? std::min(silentFrames + 1, waiting.size()) : 0;
        holdBack(std::max({used[frame], std::abs(left), std::abs(right)}) * newest.loudness / newest.ceiling);

        const Waiting now = std::exchange(waiting[oldestWaiting], newest);
        oldestWaiting = (oldestWaiting + 1) % waiting.size();
        const double through = gain();
        const double share = static_cast<double>(inside.next());
        const double change = 1 + share * (static_cast<double>(now.loudness) * through - 1);
        // Rounding could take it a hair above Ceiling.
        const float most = share == 1 ? now.ceiling : loudestSound;
        const auto changed = [&](float sample) {
            return std::clamp(static_cast<float>(change * static_cast<double>(sample)), -most, most);
        };
        const float wetLeft = changed(now.left);
        const float wetRight = changed(now.right);
        const double drySq =
            static_cast<double>(now.left) * now.left + static_cast<double>(now.right) * now.right;
        const double wetSq = static_cast<double>(wetLeft) * wetLeft + static_cast<double>(wetRight) * wetRight;
        dryPower += powerAlpha * (drySq - dryPower);
        wetPower += powerAlpha * (wetSq - wetPower);

        if (compareActive) {
            matchGain += matchAlpha * (targetMatchGain() - matchGain);
            const double compShare = static_cast<double>(compareMix.next());
            const double dryL = softCeiling(static_cast<double>(now.left) * matchGain);
            const double dryR = softCeiling(static_cast<double>(now.right) * matchGain);
            left = static_cast<float>(
                static_cast<double>(wetLeft) + compShare * (dryL - static_cast<double>(wetLeft)));
            right = static_cast<float>(
                static_cast<double>(wetRight) + compShare * (dryR - static_cast<double>(wetRight)));
        } else {
            left = wetLeft;
            right = wetRight;
        }
        lowest = std::min(lowest, through);
    }

    if (dryPower < tinyPower)
        dryPower = 0;
    if (wetPower < tinyPower)
        wetPower = 0;

    if (inside.isStill() && inside.now() == 0.0f) {
        if (!lufsMeter.isSilent())
            lufsMeter.reset();
        if (lufsOut != nullptr)
            *lufsOut = lufsSilent;
    } else {
        lufsMeter.add(sound);
        if (lufsOut != nullptr)
            *lufsOut = lufsMeter.lufs();
    }

    if (shown == nullptr)
        return;
    const auto decibels = [](double kept) { return static_cast<float>(20 * std::log10(1 / kept)); };
    if (inside.isStill() && inside.now() == 0)
        shown->last = 0; // It holds back, but nobody hears that.
    else
        *shown = {.most = std::max(shown->most, decibels(lowest)), .last = decibels(gain())};
}

// Each sample gets the average of what was held back while it waited. Each of those is as much as the sample needs,
// because the peak stays for longer than that. So the average is enough for it, and moves without a jump.
void MaximizerEffect::holdBack(float level)
{
    const float loudest = peak.next(level);
    if (loudest != measured) { // It stays the same for many frames.
        measured = loudest;
        const auto kept = static_cast<Share>(static_cast<double>(all) / static_cast<double>(std::max(1.0f, loudest)));
        needed = all - std::max(Share{1}, kept);
    }
    const double left = releaseRest * static_cast<double>(held);
    held = std::max(needed, left < nothing ? Share{0} : static_cast<Share>(left));

    sum += held - std::exchange(recent[oldestRecent], held);
    oldestRecent = (oldestRecent + 1) % recent.size();
}

double MaximizerEffect::gain() const
{
    return 1 - static_cast<double>(sum) / static_cast<double>(all * static_cast<Share>(recent.size()));
}

void MaximizerEffect::startAfresh()
{
    peak = RecentPeak(sampleRate, holdMilliseconds);
    held = 0;
    sum = 0;
    std::ranges::fill(recent, Share{0});
    dryPower = 0;
    wetPower = 0;
    matchGain = 1;
    lufsMeter.reset();
    for (SmoothGain* value : {&inside, &compareMix, &loudness, &ceiling})
        value->arrive();
}

void MaximizerEffect::clear()
{
    turnDownSound(0);
    silentFrames = waiting.size();
    inside.jumpTo(0);
    compareMix.jumpTo(0);
    set(settings); // Also after turnDown().
    startAfresh();
}

void MaximizerEffect::turnDown(float gain)
{
    if (gain == 0) // Nothing is above a Ceiling of 0.
        return clear();
    turnDownSound(gain);
    for (Waiting& each : waiting)
        each.ceiling *= gain;
    ceiling.turnDown(gain);
    const double sq = static_cast<double>(gain) * gain;
    dryPower *= sq;
    wetPower *= sq;
    lufsMeter.reset();
}

void MaximizerEffect::turnDownSound(float gain)
{
    for (Waiting& each : waiting) {
        each.left *= gain;
        each.right *= gain;
    }
    betweenLeft.turnDown(gain);
    betweenRight.turnDown(gain);
}

} // namespace iconsequence
