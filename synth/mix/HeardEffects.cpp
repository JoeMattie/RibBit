#include "synth/mix/HeardEffects.h"

#include "core/model/EffectControls.h"

#include <algorithm>

namespace iconsequence {

namespace {

template <typename Setting>
HeardValue valueOf(Setting setting)
{
    return {static_cast<float>(setting.value())};
}

NoEffect asHeard(const NoEffect& nothing)
{
    return nothing;
}

template <typename Kind>
Kind kindWith(HeardValue Kind::*);

template <auto member>
HeardValue* find(HeardEffect& effect)
{
    auto* found = std::get_if<decltype(kindWith(member))>(&effect);
    return found ? &(found->*member) : nullptr;
}

/// In the order of effectControls(). A test compares the two.
constexpr std::array<HeardValue* (*)(HeardEffect&), effectControlCount> settings{
    find<&HeardDelay::left>,
    find<&HeardDelay::right>,
    find<&HeardDelay::repeats>,
    find<&HeardDelay::highCut>,
    find<&HeardDelay::volume>,
    find<&HeardReverb::length>,
    find<&HeardReverb::gap>,
    find<&HeardReverb::gapSteps>,
    find<&HeardReverb::lowCut>,
    find<&HeardReverb::highCut>,
    find<&HeardReverb::volume>,
    find<&HeardFilter::cutoff>,
    find<&HeardFilter::resonance>,
};

} // namespace

HeardValue* settingIn(HeardEffect& effect, std::size_t control)
{
    return settings[control](effect);
}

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
