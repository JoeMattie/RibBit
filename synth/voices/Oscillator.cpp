#include "synth/voices/Oscillator.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

/// All waves are back at their start after this many cycles of the note.
constexpr double cyclesUntilRepeat = 4;

constexpr double almostNothing = 1e-6;

} // namespace

void Oscillator::start(const WaveTable* tableToPlay, double loopsInCycle, double pitch, double startCycle)
{
    cycle = startCycle;
    speed.jumpTo(pitch);
    change(tableToPlay, loopsInCycle);
}

void Oscillator::change(const WaveTable* tableToPlay, double loopsInCycle)
{
    table = tableToPlay;
    loopsPerCycle = loopsInCycle;
    layer = layerBefore = table ? &table->layerFor(speed.now() * loopsPerCycle) : nullptr;
    shareOfBefore.jumpTo(0);
    loudness.jumpTo(table && !isTooHigh(speed.now()) ? 1 : 0);
}

void Oscillator::beginTick(double fromPitch, double toPitch, int frames)
{
    const double highest = std::max(fromPitch, toPitch);
    const bool shouldSound = table && !isTooHigh(highest);
    if (loudness.now() < almostNothing)
        loudness.jumpTo(0);
    isSilent = !shouldSound && loudness.now() == 0;

    // While it fades out it keeps the last pitch that was not too high. A higher one would come out wrong.
    if (shouldSound || isSilent) {
        speed.jumpTo(fromPitch);
        speed.moveTo(toPitch, frames);
    } else {
        speed.jumpTo(speed.now());
    }
    const double step = frames / shortestFade;
    loudness.moveTo(std::clamp(loudness.now() + (shouldSound ? step : -step), 0.0, 1.0), frames);
    if (!isSilent)
        chooseLayer(shouldSound ? highest : speed.now(), frames);
}

void Oscillator::chooseLayer(double highestPitch, int frames)
{
    const double fastest = highestPitch * loopsPerCycle;
    const bool isStillFading = shareOfBefore.now() > almostNothing; // The last tick was a short one.
    if (!isStillFading || !layer->isSafeAt(fastest)) {
        layerBefore = layer;
        layer = &table->layerFor(fastest);
        shareOfBefore.jumpTo(1);
    }
    // In a very fast rise the old layer goes at once. It would turn harsh, and the rise hides the change.
    if (!layerBefore->isSafeAt(fastest))
        layerBefore = layer;
    if (layerBefore == layer)
        shareOfBefore.jumpTo(0);
    shareOfBefore.moveTo(0, frames);
}

float Oscillator::next()
{
    cycle += speed.next();
    cycle -= cyclesUntilRepeat * std::floor(cycle / cyclesUntilRepeat);
    if (isSilent)
        return 0;

    const double loops = cycle * loopsPerCycle;
    const double place = loops - std::floor(loops);
    float value = layer->at(place);
    if (layer != layerBefore)
        value = std::lerp(value, layerBefore->at(place), static_cast<float>(shareOfBefore.next()));
    return value * static_cast<float>(loudness.next());
}

} // namespace iconsequence
