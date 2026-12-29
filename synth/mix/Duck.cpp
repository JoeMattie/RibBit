#include "synth/mix/Duck.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.

// Fast enough that the start of a note is clear. After a short note, the first echo at 3 steps and 120 beats a minute has
// come up to 3 dB below where it belongs. In a rest of one step it stays 10 dB below, so that it does not get between the
// notes of a phrase.
constexpr double downSeconds = 0.01;
constexpr double upSeconds = 0.2;

// In decibels below the loudest of the last seconds. A note counts in full also where it is soft or has got quieter while
// it is held. The end of its Release does not count any more.
constexpr float countsInFull = 12;
constexpr float countsNoMore = 36;
constexpr float usualFallsPerSecond = 3; // Slower than a long Release, or echoes would never come up over that.
constexpr float quietestUsual = -54;     // Below fullLevel. What is far below that is hardly heard, and holds nothing.

constexpr float nothing = 1e-4f; // Of `held`. That is 80 dB below the echoes.

float shareOfFrame(double seconds, double sampleRate)
{
    return static_cast<float>(1 - std::exp(-1 / (seconds * sampleRate)));
}

} // namespace

Duck::Duck(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , moveFrames(static_cast<int>(moveSeconds * sampleRate))
    , downStep(shareOfFrame(downSeconds, sampleRate))
    , upStep(shareOfFrame(upSeconds, sampleRate))
    , usualStep(static_cast<float>(usualFallsPerSecond / sampleRate))
    , loudness(sampleRate, fullLevel)
    , usual(quietestUsual)
{
}

void Duck::follow(HeardValue wanted, bool isEffectSilent)
{
    if (isOff() && wanted.now > 0) // It has not listened, so what it knows is old.
        startAfresh(true);
    amount.follow(shareOf(wanted), moveFrames);
    if (isEffectSilent)
        amount.arrive();
}

void Duck::holdBack(StereoBlock sound, std::span<const float> played)
{
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame) {
        listenTo(played[frame]);
        const float now = 1 - amount.next() * held;
        sound.left[frame] *= now;
        sound.right[frame] *= now;
    }
}

void Duck::listenTo(float level)
{
    loudness.add(level);
    usual = std::max({usual - usualStep, loudness.decibels(), quietestUsual});
    const float below = usual - loudness.decibels();
    const float aim = std::clamp((countsNoMore - below) / (countsNoMore - countsInFull), 0.0f, 1.0f);
    held += (aim > held ? downStep : upStep) * (aim - held);
    if (loudness.isNothing() && held < nothing) { // From here on it is like a new one.
        held = 0;
        usual = quietestUsual;
    }
}

void Duck::startAfresh(bool isEffectSilent)
{
    loudness.forget();
    usual = quietestUsual;
    if (isEffectSilent)
        held = 0;
}

void keepLouder(std::span<float> levels, StereoBlock sound)
{
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame)
        levels[frame] = std::max({levels[frame], std::abs(sound.left[frame]), std::abs(sound.right[frame])});
}

void keepLouder(std::span<float> levels, std::span<const float> others)
{
    std::ranges::transform(levels, others, levels.begin(), [](float one, float other) { return std::max(one, other); });
}

} // namespace iconsequence
