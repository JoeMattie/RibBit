#include "synth/voices/Oscillator.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

/// All waves are back at their start after this many cycles of the note.
constexpr double cyclesUntilRepeat = 4;

constexpr double almostNothing = 1e-6;

} // namespace

void Oscillator::start(const Source& newSource, double pitch, double loudness, double startCycle)
{
    cycle = startCycle;
    jumpTo(newSource, pitch, loudness);
}

void Oscillator::jumpTo(const Source& newSource, double pitch, double loudness)
{
    source = newSource;
    speed.jumpTo(pitch);
    level.jumpTo(loudness);
    layer = layerBefore = source.table ? &source.table->layerFor(pitch * source.loopsPerCycle) : nullptr;
    shareOfBefore.jumpTo(0);
}

void Oscillator::beginTick(const Source& newSource, double pitch, double loudness, int frames)
{
    if (newSource != source)
        jumpTo(newSource, pitch, loudness);
    if (level.now() < almostNothing) {
        level.jumpTo(0);
        speed.jumpTo(pitch);
    }
    isSilent = !source.table || (level.now() == 0 && loudness == 0);

    const double highest = std::max(speed.now(), pitch);
    speed.moveTo(pitch, frames);
    level.moveTo(loudness, frames);
    if (!isSilent)
        chooseLayer(highest, frames);
}

void Oscillator::chooseLayer(double highestPitch, int frames)
{
    const double fastest = highestPitch * source.loopsPerCycle;
    const bool isStillFading = shareOfBefore.now() > almostNothing; // The last tick was a short one.
    if (!isStillFading || !layer->isSafeAt(fastest)) {
        layerBefore = layer;
        layer = &source.table->layerFor(fastest);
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

    const double loops = cycle * source.loopsPerCycle;
    const double place = loops - std::floor(loops);
    float value = layer->at(place);
    if (layer != layerBefore)
        value = std::lerp(value, layerBefore->at(place), static_cast<float>(shareOfBefore.next()));
    return value * static_cast<float>(level.next());
}

} // namespace iconsequence
