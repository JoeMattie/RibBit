#include "synth/mix/HeardEffects.h"

#include <algorithm>

namespace iconsequence {

namespace {

template <typename Setting>
HeardValue valueOf(Setting setting)
{
    return {static_cast<float>(setting.value())};
}

template <typename Setting>
HeardValue halvesOf(Setting setting)
{
    return {static_cast<float>(setting.value()) / 2};
}

NoEffect asHeard(const NoEffect& nothing)
{
    return nothing;
}

} // namespace

HeardDelay asHeard(const Delay& delay)
{
    return {.left = valueOf(delay.left),
        .right = valueOf(delay.right),
        .repeats = valueOf(delay.repeats),
        .highCut = valueOf(delay.highCut),
        .volume = valueOf(delay.volume),
        .isOn = delay.isOn};
}

HeardReverb asHeard(const Reverb& reverb)
{
    return {.length = valueOf(reverb.length),
        .gapSync = reverb.gapSync,
        .gap = valueOf(reverb.gap),
        .gapSteps = valueOf(reverb.gapSteps),
        .lowCut = valueOf(reverb.lowCut),
        .highCut = valueOf(reverb.highCut),
        .volume = valueOf(reverb.volume),
        .isOn = reverb.isOn};
}

HeardFilter asHeard(const TrackFilter& filter)
{
    return {.type = filter.type,
        .cutoff = valueOf(filter.cutoff),
        .resonance = valueOf(filter.resonance),
        .isOn = filter.isOn};
}

HeardEq asHeard(const Eq& eq)
{
    HeardEq heard{.bands = {}, .isOn = eq.isOn};
    std::ranges::transform(eq.bands, heard.bands.begin(), [](const EqBand& band) {
        return HeardEqBand{.type = band.type,
            .frequency = valueOf(band.frequency),
            .gain = {static_cast<float>(band.gain.value()) / 2},
            .q = {static_cast<float>(band.q.value()) / 10}};
    });
    return heard;
}

HeardCompressor asHeard(const Compressor& compressor)
{
    return {.threshold = valueOf(compressor.threshold),
        .ratio = halvesOf(compressor.ratio),
        .attack = valueOf(compressor.attack),
        .release = valueOf(compressor.release),
        .gain = halvesOf(compressor.gain),
        .isOn = compressor.isOn};
}

HeardTubeDrive asHeard(const TubeDrive& drive)
{
    return {.drive = valueOf(drive.drive),
        .tone = valueOf(drive.tone),
        .volume = halvesOf(drive.volume),
        .isOn = drive.isOn};
}

HeardPumper asHeard(const Pumper& pumper)
{
    return {.sync = pumper.sync,
        .steps = valueOf(pumper.steps),
        .speed = {static_cast<float>(pumper.speed.value()) / 10},
        .depth = valueOf(pumper.depth),
        .attack = valueOf(pumper.attack),
        .hold = valueOf(pumper.hold),
        .release = valueOf(pumper.release),
        .shape = valueOf(pumper.shape),
        .shift = valueOf(pumper.shift),
        .isOn = pumper.isOn};
}

HeardRack rackOf(const Song& song)
{
    HeardRack rack;
    std::ranges::transform(song.effects, rack.effects.begin(), [](const Effect& effect) {
        return std::visit([](const auto& kind) { return HeardEffect(asHeard(kind)); }, effect);
    });
    for (std::size_t track = 0; track < rack.sends.size(); ++track)
        std::ranges::transform(song.tracks[track].sends, rack.sends[track].begin(), valueOf<Volume>);
    return rack;
}

} // namespace iconsequence
