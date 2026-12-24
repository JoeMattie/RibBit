#include "synth/voices/Oscillator.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

void Oscillator::start(const WaveTable& table, double loopsPerSample)
{
    phase = 0;
    speed.jumpTo(loopsPerSample);
    tableInUse = &table;
    layer = layerBefore = &table.layerFor(loopsPerSample);
    shareOfBefore.jumpTo(0);
}

void Oscillator::beginTick(const WaveTable& table, double loopsPerSample, int frames)
{
    const double fastest = std::max(speed.now(), loopsPerSample);
    if (tableInUse != &table) {
        tableInUse = &table;
        layer = layerBefore = &table.layerFor(fastest);
        shareOfBefore.jumpTo(0);
    }
    constexpr double almostNothing = 1e-6;
    const bool isStillFading = shareOfBefore.now() > almostNothing; // The last tick was a short one.
    if (!isStillFading || !layer->isSafeAt(fastest)) {
        layerBefore = layer;
        layer = &table.layerFor(fastest);
        shareOfBefore.jumpTo(1);
    }
    // In a very fast rise the old layer goes at once. It would turn harsh, and the rise hides the change.
    if (!layerBefore->isSafeAt(fastest))
        layerBefore = layer;
    if (layerBefore == layer)
        shareOfBefore.jumpTo(0);
    shareOfBefore.moveTo(0, frames);
    speed.moveTo(loopsPerSample, frames);
}

float Oscillator::next()
{
    phase += speed.next();
    phase -= std::floor(phase);
    const float value = layer->at(phase);
    if (layer == layerBefore)
        return value;
    return std::lerp(value, layerBefore->at(phase), static_cast<float>(shareOfBefore.next()));
}

} // namespace iconsequence
