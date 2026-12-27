#include "synth/voices/Oscillator.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

/// All waves are back at their start after this many cycles of the note.
constexpr double cyclesUntilRepeat = 4;

constexpr double almostNothing = 1e-6;

} // namespace

void Oscillator::start(const WaveSource& newSource, double pitch, double loudness, double startCycle)
{
    cycle = startCycle;
    jumpTo(newSource, pitch, loudness);
}

void Oscillator::jumpTo(const WaveSource& newSource, double pitch, double loudness)
{
    playing.source = newSource;
    speed.jumpTo(pitch);
    level.jumpTo(loudness);
    layer = layerBefore = newSource.table ? newSource.table->layerNumberFor(pitch * newSource.loopsPerCycle) : 0;
    useLayers(playing);
    shareOfBefore.jumpTo(0);
}

void Oscillator::useLayers(Reader& reader) const
{
    const WaveTable* const table = reader.source.table;
    reader.layer = table ? &table->layer(layer) : nullptr;
    reader.layerBefore = table ? &table->layer(layerBefore) : nullptr;
}

void Oscillator::beginTick(
    const WaveSource& newSource, const WaveSource& sourceBefore, double pitch, double loudness, int frames)
{
    if (playing.source == sourceBefore)
        playing.source = newSource;
    beginTick(newSource, pitch, loudness, frames);
    leaving.source = sourceBefore;
    useLayers(leaving);
    readsOneLayer = false;
}

void Oscillator::beginTick(const WaveSource& newSource, double pitch, double loudness, int frames)
{
    if (newSource != playing.source)
        jumpTo(newSource, pitch, loudness);
    if (level.now() < almostNothing) {
        level.jumpTo(0);
        speed.jumpTo(pitch);
    }
    isSilent = !newSource.table || (level.now() == 0 && loudness == 0);

    const double highest = std::max(speed.now(), pitch);
    speed.moveTo(pitch, frames);
    level.moveTo(loudness, frames);
    if (!isSilent)
        chooseLayer(highest, frames);
    readsOneLayer = layer == layerBefore && newSource.pulseWidth == 0;
}

void Oscillator::chooseLayer(double highestPitch, int frames)
{
    const WaveTable& table = *playing.source.table;
    const double fastest = highestPitch * playing.source.loopsPerCycle;
    const auto isSafe = [&](std::size_t number) { return table.layer(number).isSafeAt(fastest); };
    const bool isStillFading = shareOfBefore.now() > almostNothing; // The last tick was a short one.
    if (!isStillFading || !isSafe(layer)) {
        layerBefore = layer;
        layer = table.layerNumberFor(fastest);
        shareOfBefore.jumpTo(1);
    }
    // In a very fast rise the old layer goes at once. It would turn harsh, and the rise hides the change.
    if (!isSafe(layerBefore))
        layerBefore = layer;
    if (layerBefore == layer)
        shareOfBefore.jumpTo(0);
    shareOfBefore.moveTo(0, frames);
    useLayers(playing);
}

inline float Oscillator::Reader::at(double place, float shareOfOther) const
{
    const float value = source.at(*layer, place);
    return layer == layerBefore ? value : std::lerp(value, source.at(*layerBefore, place), shareOfOther);
}

float Oscillator::next(float shareOfOldSource)
{
    cycle += speed.next();
    cycle -= cyclesUntilRepeat * std::floor(cycle / cyclesUntilRepeat);
    if (isSilent)
        return 0;

    const double loops = cycle * playing.source.loopsPerCycle;
    const double place = loops - std::floor(loops);
    const float value = readsOneLayer ? playing.layer->at(place) : mixedAt(place, shareOfOldSource);
    return value * static_cast<float>(level.next());
}

float Oscillator::mixedAt(double place, float shareOfOldSource)
{
    const float shareOfLayer = layer == layerBefore ? 0.0f : static_cast<float>(shareOfBefore.next());
    const float value = playing.at(place, shareOfLayer);
    if (shareOfOldSource == 0)
        return value;
    return std::lerp(value, leaving.at(place, shareOfLayer), shareOfOldSource);
}

} // namespace iconsequence
