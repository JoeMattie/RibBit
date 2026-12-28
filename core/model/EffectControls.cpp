#include "core/model/EffectControls.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <variant>

namespace iconsequence {

namespace {

/// Of the effects that were there when notes learned to change them.
constexpr int firstSongVersion = 17;

template <typename Kind, typename Value>
Kind kindWith(Value Kind::*);
template <typename Kind, typename Value>
Value valueWith(Value Kind::*);

template <auto member>
constexpr EffectControl control(std::string_view kind,
    std::string_view setting,
    SlideBy slides,
    int partsInOne = 1,
    int songVersion = firstSongVersion)
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueWith(member));
    return {kind, setting, Value::lowest, Value::highest, slides, songVersion,
        [](const Effect& effect) {
            const auto* found = std::get_if<Kind>(&effect);
            return found ? std::optional((found->*member).value()) : std::nullopt;
        },
        [](Effect& effect, int value) {
            if (auto* found = std::get_if<Kind>(&effect))
                found->*member = Value::clamped(value);
        },
        partsInOne};
}

constexpr std::array<EffectControl, effectControlCount> all{
    control<&Delay::left>("delay", "left", SlideBy::jump),
    control<&Delay::right>("delay", "right", SlideBy::jump),
    control<&Delay::repeats>("delay", "repeats", SlideBy::even),
    control<&Delay::highCut>("delay", "high_cut", SlideBy::octaves),
    control<&Delay::volume>("delay", "volume", SlideBy::even),
    control<&Reverb::length>("reverb", "length_ms", SlideBy::even),
    control<&Reverb::gap>("reverb", "gap_ms", SlideBy::jump),
    control<&Reverb::gapSteps>("reverb", "gap_steps", SlideBy::jump, 10),
    control<&Reverb::lowCut>("reverb", "low_cut", SlideBy::octaves),
    control<&Reverb::highCut>("reverb", "high_cut", SlideBy::octaves),
    control<&Reverb::volume>("reverb", "volume", SlideBy::even),
    control<&TrackFilter::cutoff>("filter", "cutoff", SlideBy::octaves),
    control<&TrackFilter::resonance>("filter", "resonance", SlideBy::even),
    control<&Compressor::threshold>("compressor", "threshold", SlideBy::even),
    control<&Compressor::ratio>("compressor", "ratio", SlideBy::even, 2),
    control<&Compressor::attack>("compressor", "attack_ms", SlideBy::octaves),
    control<&Compressor::release>("compressor", "release_ms", SlideBy::octaves),
    control<&Compressor::gain>("compressor", "gain", SlideBy::even, 2),
    control<&TubeDrive::drive>("tube_drive", "drive", SlideBy::even, 1, tubeDriveVersion),
    control<&TubeDrive::tone>("tube_drive", "tone", SlideBy::even, 1, tubeDriveVersion),
    control<&TubeDrive::volume>("tube_drive", "volume", SlideBy::even, 2, tubeDriveVersion),
};

} // namespace

ControlValue EffectControl::stored(int value) const
{
    return static_cast<double>(value) / partsInOne;
}

std::optional<int> EffectControl::from(const ControlValue& stored) const
{
    const auto* number = std::get_if<double>(&stored);
    const double parts = number ? *number * partsInOne : 0.0;
    const bool fits = number && parts >= lowest && parts <= highest;
    return fits ? std::optional(static_cast<int>(std::lround(parts))) : std::nullopt;
}

std::span<const EffectControl, effectControlCount> effectControls()
{
    return all;
}

std::optional<std::size_t> findEffectControl(std::string_view kind, std::string_view setting)
{
    const auto found = std::ranges::find_if(
        all, [&](const EffectControl& each) { return each.kind == kind && each.setting == setting; });
    return found == all.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - all.begin()));
}

} // namespace iconsequence
