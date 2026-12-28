#include "synth/voices/Oscillator.h"

#include <algorithm>
#include <array>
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
    speedOfLayer = pitch * source.loopsPerCycle;
    layer = layerBefore = source.table ? &source.table->layerFor(speedOfLayer) : nullptr;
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
}

void Oscillator::Reader::chooseLayer(double highestPitch, int frames)
{
    const double fastest = highestPitch * source.loopsPerCycle;
    if (fastest == speedOfLayer && layer == layerBefore)
        return; // As nearly always. Looking through all layers takes long.
    const auto isSafe = [&](const WaveLayer* one) { return one->isSafeAt(fastest); };
    const bool isStillFading = shareOfBefore.now() > almostNothing; // The last tick was a short one.
    if (!isStillFading || !isSafe(layer)) {
        layerBefore = layer;
        layer = &source.table->layerFor(fastest);
        speedOfLayer = fastest;
        shareOfBefore.jumpTo(1);
    }
    // In a very fast rise the old layer goes at once. It would turn harsh, and the rise hides the change.
    if (!isSafe(layerBefore))
        layerBefore = layer;
    if (layerBefore == layer)
        shareOfBefore.jumpTo(0);
    shareOfBefore.moveTo(0, frames);
}

void Oscillator::Reader::read(std::span<const double> places, std::span<float> values)
{
    source.read(*layer, places, values);
    if (layer == layerBefore)
        return;
    std::array<float, longestTick> before;
    source.read(*layerBefore, places, std::span(before).first(places.size()));
    for (std::size_t frame = 0; frame < places.size(); ++frame)
        values[frame] = std::lerp(values[frame], before[frame], static_cast<float>(shareOfBefore.next()));
}

void Oscillator::addTo(std::span<float> out, std::span<const float> sharesOfOldSource)
{
    static_assert(longestTick <= WaveLayer::mostAtOnce);
    const std::size_t count = out.size();
    std::array<double, longestTick> cycles;
    for (std::size_t frame = 0; frame < count; ++frame) {
        cycle += speed.next();
        if (cycle >= cyclesUntilRepeat)
            cycle -= cyclesUntilRepeat * std::floor(cycle / cyclesUntilRepeat);
        cycles[frame] = cycle;
    }
    if (isSilent)
        return;

    std::array<double, longestTick> loops;
    for (std::size_t frame = 0; frame < count; ++frame) {
        const double loop = cycles[frame] * playing.source.loopsPerCycle;
        loops[frame] = loop - static_cast<double>(static_cast<int>(loop)); // On Windows, std::floor takes much longer.
    }
    const std::span<const double> places = std::span(loops).first(count);
    std::array<float, longestTick> values;
    playing.read(places, std::span(values).first(count));
    if (!sharesOfOldSource.empty() && leaving.layer) {
        std::array<float, longestTick> old;
        leaving.read(places, std::span(old).first(count));
        for (std::size_t frame = 0; frame < count; ++frame)
            values[frame] = std::lerp(values[frame], old[frame], sharesOfOldSource[frame]);
    }
    for (std::size_t frame = 0; frame < count; ++frame) {
        const float value = values[frame] * static_cast<float>(level.next());
        out[frame] += value;
    }
}

float Oscillator::next(float shareOfOldSource)
{
    float value = 0;
    if (shareOfOldSource == 0)
        addTo({&value, 1});
    else
        addTo({&value, 1}, {&shareOfOldSource, 1});
    return value;
}

} // namespace iconsequence
