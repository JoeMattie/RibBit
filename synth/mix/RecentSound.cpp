#include "synth/mix/RecentSound.h"

#include <algorithm>
#include <limits>

namespace iconsequence {

namespace {

constexpr std::size_t framesOfMoment = 48; // Enough to tell one place in a wave from another.
constexpr double longestWave = 0.023;      // In seconds. The lowest notes that a loudspeaker plays are shorter.

float differenceOf(std::span<const float> one, std::span<const float> other)
{
    float sum = 0;
    for (std::size_t frame = 0; frame < framesOfMoment; ++frame) {
        const float apart = one[frame] - other[frame];
        sum += apart * apart;
    }
    return sum;
}

/// What came so many frames before the end comes next, and what was missing there at the end fades with it.
void repeat(std::span<const float> sound, std::size_t framesOfWave, std::span<float> out)
{
    const float missing = sound.back() - sound[sound.size() - 1 - framesOfWave];
    for (std::size_t frame = 0; frame < out.size(); ++frame)
        out[frame] = frame < framesOfWave ? sound[sound.size() - framesOfWave + frame] : out[frame - framesOfWave];
    for (float& sample : out)
        sample += missing;
}

} // namespace

RecentSound::RecentSound(double sampleRate)
    : framesKept(static_cast<std::size_t>(longestWave * sampleRate) + framesOfMoment)
{
    for (Side* side : {&left, &right})
        side->twice.resize(2 * framesKept);
}

void RecentSound::take(StereoBlock sound)
{
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame) {
        left.twice[next] = left.twice[next + framesKept] = sound.left[frame];
        right.twice[next] = right.twice[next + framesKept] = sound.right[frame];
        const bool isNothing = sound.left[frame] == 0 && sound.right[frame] == 0;
        soundingFrames = isNothing ? std::max(soundingFrames - 1, 0) : static_cast<int>(framesOfMoment);
        next = next + 1 == framesKept ? 0 : next + 1;
    }
}

void RecentSound::clear()
{
    for (Side* side : {&left, &right})
        std::ranges::fill(side->twice, 0.0f);
    soundingFrames = 0;
}

std::span<const float> RecentSound::Side::sinceLongAgo(std::size_t oldest) const
{
    return std::span(twice).subspan(oldest, twice.size() / 2);
}

/// How long ago the moment was that is most like the last one, on both sides together.
std::size_t RecentSound::framesOfWave() const
{
    const std::span<const float> onLeft = left.sinceLongAgo(next);
    const std::span<const float> onRight = right.sinceLongAgo(next);
    std::size_t best = framesOfMoment;
    float least = std::numeric_limits<float>::max();
    for (std::size_t frames = framesOfMoment; frames <= framesKept - framesOfMoment; ++frames) {
        const std::size_t start = framesKept - framesOfMoment - frames;
        const float difference = differenceOf(onLeft.subspan(start), onLeft.last(framesOfMoment))
            + differenceOf(onRight.subspan(start), onRight.last(framesOfMoment));
        if (difference < least) {
            least = difference;
            best = frames;
        }
    }
    return best;
}

void RecentSound::goOn(StereoBlock out) const
{
    if (isSilent()) {
        out.clear();
        return;
    }
    const std::size_t frames = framesOfWave();
    repeat(left.sinceLongAgo(next), frames, out.left);
    repeat(right.sinceLongAgo(next), frames, out.right);
}

} // namespace iconsequence
