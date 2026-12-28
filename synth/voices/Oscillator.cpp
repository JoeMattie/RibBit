#include "synth/voices/Oscillator.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace iconsequence {

namespace {

/// All waves are back at their start after this many cycles of the note.
constexpr double cyclesUntilRepeat = 4;

constexpr double almostNothing = 1e-6;

Four mixed(Four from, Four to, Four shares)
{
    std::array<float, 4> values, ends, places;
    from.to(values.data());
    to.to(ends.data());
    shares.to(places.data());
    for (std::size_t one = 0; one < values.size(); ++one)
        values[one] = std::lerp(values[one], ends[one], places[one]);
    return Four::from(values.data());
}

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

Four Oscillator::Reader::next(const FourPlaces& places, std::size_t count)
{
    const Four value = source.at(*layer, places);
    return layer == layerBefore ? value : mixed(value, source.at(*layerBefore, places), nextFour(count, shareOfBefore));
}

Four Oscillator::mixedAt(const FourPlaces& places, std::size_t count, const Four* sharesOfOldSource)
{
    const Four value = playing.next(places, count);
    return sharesOfOldSource ? mixed(value, leaving.next(places, count), *sharesOfOldSource) : value;
}

/// The next places in time. Every sample waits for the one before it, so nothing else may stand in that way: whether the
/// cycles start again is looked at once for all four, and only then they go the long way.
static FourPlaces nextCycles(std::size_t count, double& cycle, Ramp& speed)
{
    const double cycleBefore = cycle;
    const Ramp speedBefore = speed;
    const FourPlaces cycles = fourOf(count, [&] { return cycle += speed.next(); });
    if (cycle < cyclesUntilRepeat) [[likely]]
        return cycles;
    cycle = cycleBefore;
    speed = speedBefore;
    return fourOf(count, [&] {
        cycle += speed.next();
        return cycle -= cyclesUntilRepeat * std::floor(cycle / cyclesUntilRepeat);
    });
}

void Oscillator::addTo(FoursOfTick& out, std::size_t frames, const FoursOfTick* sharesOfOldSource)
{
    // In copies that nothing else points to, these can stay in the registers of the processor.
    double cycleNow = cycle;
    Ramp speedNow = speed, levelNow = level;
    const double loopsPerCycle = playing.source.loopsPerCycle;
    const bool isFading = sharesOfOldSource && leaving.layer;
    const bool isMixed = isFading || playing.layer != playing.layerBefore;
    for (std::size_t four = 0; 4 * four < frames; ++four) {
        const std::size_t count = samplesInFour(four, frames);
        const FourPlaces cycles = nextCycles(count, cycleNow, speedNow);
        if (isSilent)
            continue;
        const FourPlaces places = (cycles * loopsPerCycle).rest();
        const Four value = isMixed ? mixedAt(places, count, isFading ? &(*sharesOfOldSource)[four] : nullptr)
                                   : playing.source.at(*playing.layer, places);
        out[four] = out[four] + value * nextFour(count, levelNow);
    }
    cycle = cycleNow;
    speed = speedNow;
    level = levelNow;
}

float Oscillator::next(float shareOfOldSource)
{
    const FoursOfTick shares{Four::of(shareOfOldSource)};
    FoursOfTick out{Four::of(0)};
    addTo(out, 1, shareOfOldSource == 0 ? nullptr : &shares);
    std::array<float, 4> values;
    out[0].to(values.data());
    return values[0];
}

} // namespace iconsequence
