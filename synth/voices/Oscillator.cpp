#include "synth/voices/Oscillator.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

void Oscillator::start(const WaveTable& table, double loopsPerSample)
{
    phase = 0;
    speed.jumpTo(loopsPerSample);
    speedAimedAt = loopsPerSample;
    layer = layerBefore = &table.layerFor(loopsPerSample);
}

void Oscillator::beginTick(const WaveTable& table, double loopsPerSample)
{
    layerBefore = layer;
    layer = &table.layerFor(std::max(speedAimedAt, loopsPerSample));
    shareOfBefore.jumpTo(1);
    shareOfBefore.moveTo(0);
    speed.moveTo(loopsPerSample);
    speedAimedAt = loopsPerSample;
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
