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
    leaving = {};
    jumpTo(newSource, pitch, loudness);
}

void Oscillator::jumpTo(const WaveSource& newSource, double pitch, double loudness)
{
    speed.jumpTo(pitch);
    level.jumpTo(loudness);
    playing.jumpTo(newSource, pitch);
}

void Oscillator::Reader::jumpTo(const WaveSource& newSource, double pitch)
{
    source = newSource;
    layer = layerBefore = source.table ? &source.table->layerFor(pitch * source.loopsPerCycle) : nullptr;
    shareOfBefore.jumpTo(0);
}

void Oscillator::beginTick(const WaveSource& newSource, double pitch, double loudness, int frames)
{
    leaving = {};
    moveTo(newSource, pitch, loudness, frames);
}

void Oscillator::beginTick(
    const WaveSource& newSource, const WaveSource& sourceBefore, double pitch, double loudness, int frames)
{
    const double highest = std::max(speed.now(), pitch);
    if (playing.source == sourceBefore) {
        leaving = playing;
        playing.jumpTo(newSource, highest);
    } else if (leaving.source != sourceBefore) {
        leaving.jumpTo(sourceBefore, highest);
    }
    moveTo(newSource, pitch, loudness, frames);
    if (!isSilent)
        leaving.chooseLayer(highest, frames);
    readsOneLayer = false;
}

void Oscillator::moveTo(const WaveSource& newSource, double pitch, double loudness, int frames)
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
        playing.chooseLayer(highest, frames);
    readsOneLayer = playing.layer == playing.layerBefore && newSource.pulseWidth == 0;
}

void Oscillator::Reader::chooseLayer(double highestPitch, int frames)
{
    const double fastest = highestPitch * source.loopsPerCycle;
    const auto isSafe = [&](const WaveLayer* one) { return one->isSafeAt(fastest); };
    const bool isStillFading = shareOfBefore.now() > almostNothing; // The last tick was a short one.
    if (!isStillFading || !isSafe(layer)) {
        layerBefore = layer;
        layer = &source.table->layerFor(fastest);
        shareOfBefore.jumpTo(1);
    }
    // In a very fast rise the old layer goes at once. It would turn harsh, and the rise hides the change.
    if (!isSafe(layerBefore))
        layerBefore = layer;
    if (layerBefore == layer)
        shareOfBefore.jumpTo(0);
    shareOfBefore.moveTo(0, frames);
}

inline float Oscillator::Reader::next(double place)
{
    const float value = source.at(*layer, place);
    if (layer == layerBefore)
        return value;
    return std::lerp(value, source.at(*layerBefore, place), static_cast<float>(shareOfBefore.next()));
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
    const float value = playing.next(place);
    if (shareOfOldSource == 0)
        return value;
    return std::lerp(value, leaving.next(place), shareOfOldSource);
}

} // namespace iconsequence
