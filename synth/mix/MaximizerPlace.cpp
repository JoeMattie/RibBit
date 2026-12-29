#include "synth/mix/MaximizerPlace.h"

#include "synth/mix/ShortFade.h"

#include <algorithm>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.

} // namespace

MaximizerPlace::MaximizerPlace(double sampleRate, int longestEnd)
    : moveFrames(static_cast<int>(moveSeconds * sampleRate))
    , delayFrames(MaximizerEffect::delayFrames(sampleRate))
    , effect(sampleRate)
    , silentFrames(delayFrames)
{
    ends.prepare(longestEnd);
}

void MaximizerPlace::follow(const HeardMaximizer* wanted, bool startsAfresh)
{
    if (wanted != nullptr && !isUsed())
        framesToFill = delayFrames;
    share.moveTo(wanted != nullptr ? 1.0f : 0.0f, moveFrames);
    if (startsAfresh || silentFrames == delayFrames)
        arrive();
    if (wanted == nullptr)
        return;
    effect.follow(*wanted);
    if (startsAfresh)
        effect.startAfresh();
}

void MaximizerPlace::countSilence(float left, float right)
{
    silentFrames = left == 0 && right == 0 ? std::min(silentFrames + 1, delayFrames) : 0;
}

/// The same for a whole block, from its end back to the last sample that is not 0.
void MaximizerPlace::countSilence(StereoBlock sound)
{
    const std::size_t frames = sound.left.size();
    std::size_t silent = 0;
    while (silent < frames && sound.left[frames - 1 - silent] == 0 && sound.right[frames - 1 - silent] == 0)
        ++silent;
    silentFrames = std::min(static_cast<int>(silent) + (silent == frames ? silentFrames : 0), delayFrames);
}

void MaximizerPlace::arrive()
{
    share.arrive();
    framesToFill = 0;
}

void MaximizerPlace::letThrough(StereoBlock sound, StereoBlock room, Squash* shown)
{
    ends.addTo(sound, gainOfEnds); // Also when the Maximizer is gone before they are.
    if (!isUsed()) {
        countSilence(sound);
        return;
    }
    std::ranges::copy(sound.left, room.left.begin());
    std::ranges::copy(sound.right, room.right.begin());
    effect.letThrough(room, shown);
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame) {
        countSilence(sound.left[frame], sound.right[frame]);
        const float now = framesToFill > 0 ? 0 : share.next();
        framesToFill = std::max(0, framesToFill - 1);
        const auto between = [now](float past, float through) {
            return now == 1 ? through : past + now * (through - past); // Rounding could take it above Ceiling.
        };
        sound.left[frame] = between(sound.left[frame], room.left[frame]);
        sound.right[frame] = between(sound.right[frame], room.right[frame]);
        if (silentFrames == delayFrames)
            arrive(); // Nobody can hear a jump.
    }
    if (!isUsed())
        effect.clear(); // So that nothing of it is there when the next one comes.
}

bool MaximizerPlace::takeEnd(StereoBlock last)
{
    if (!isUsed())
        return false;
    add(ends.roomForAnother(), last);
    last.clear();
    return true;
}

void MaximizerPlace::turnDown(float gain)
{
    effect.turnDown(gain);
    gainOfEnds *= gain;
}

void MaximizerPlace::clear()
{
    effect.clear();
    ends.clear();
    gainOfEnds = 1;
    share.jumpTo(0);
    framesToFill = 0;
    silentFrames = delayFrames;
}

} // namespace iconsequence
