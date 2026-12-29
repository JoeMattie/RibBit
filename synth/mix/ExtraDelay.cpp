#include "synth/mix/ExtraDelay.h"

#include <algorithm>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.

} // namespace

ExtraDelay::ExtraDelay(double sampleRate, int longest)
    : moveFrames(static_cast<int>(moveSeconds * sampleRate))
    , samples(static_cast<std::size_t>(longest) + 1)
    , silentFrames(static_cast<int>(samples.size()))
    , framesIn(silentFrames)
{
}

void ExtraDelay::waitFor(int frames)
{
    wanted = std::clamp(frames, 0, static_cast<int>(samples.size()) - 1);
    jumpWhileSilent();
}

void ExtraDelay::letThrough(StereoBlock sound)
{
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame) {
        take({sound.left[frame], sound.right[frame]});
        const Sample out = nextOut();
        sound.left[frame] = out.left;
        sound.right[frame] = out.right;
        jumpWhileSilent(); // Here too, and not only once in a block, or the size of the blocks would change the sound.
    }
}

void ExtraDelay::beginInMidSound()
{
    clear();
    leaving = coming = framesIn = 0;
    silentFrames = 0; // It was not silent before, so it must not jump.
}

void ExtraDelay::turnDown(float gain)
{
    for (Sample& sample : samples)
        sample = {gain * sample.left, gain * sample.right};
}

void ExtraDelay::clear()
{
    if (!isSilent())
        std::ranges::fill(samples, Sample{});
    silentFrames = static_cast<int>(samples.size());
    jumpWhileSilent();
}

void ExtraDelay::jumpWhileSilent()
{
    if (!isSilent())
        return;
    leaving = coming = wanted;
    framesIn = static_cast<int>(samples.size());
}

void ExtraDelay::take(Sample sample)
{
    newest = newest + 1 == samples.size() ? 0 : newest + 1;
    samples[newest] = sample;
    const bool isNothing = sample.left == 0 && sample.right == 0;
    const int most = static_cast<int>(samples.size());
    silentFrames = isNothing ? std::min(silentFrames + 1, most) : 0;
    framesIn = std::min(framesIn + 1, most);
}

/// Another time that is wanted on the way waits until it has arrived.
ExtraDelay::Sample ExtraDelay::nextOut()
{
    if (leaving == coming && coming != wanted && framesIn > wanted) {
        coming = wanted;
        share.jumpTo(0);
        share.moveTo(1, moveFrames);
    }
    const Sample next = ago(coming);
    if (leaving == coming)
        return next;
    const Sample before = ago(leaving);
    const float now = share.next();
    if (share.isStill())
        leaving = coming;
    return {before.left + now * (next.left - before.left), before.right + now * (next.right - before.right)};
}

ExtraDelay::Sample ExtraDelay::ago(int frames) const
{
    const auto back = static_cast<std::size_t>(frames);
    return samples[newest >= back ? newest - back : newest + samples.size() - back];
}

} // namespace iconsequence
