#include "core/model/EffectControls.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <variant>

namespace iconsequence {

namespace {

template <typename Kind, typename Value>
Kind kindWith(Value Kind::*);
template <typename Kind, typename Value>
Value valueWith(Value Kind::*);

template <auto member>
constexpr EffectControl control(std::string_view kind, std::string_view setting, SlideBy slides, int partsInOne = 1)
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueWith(member));
    return {kind, setting, Value::lowest, Value::highest, slides, 17,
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

/// A setting of one of the bands of an EQ, which count from 0 here.
template <std::size_t band, auto member>
constexpr EffectControl ofBand(std::string_view setting, SlideBy slides, int partsInOne = 1)
{
    using Value = decltype(valueWith(member));
    return {"eq", setting, Value::lowest, Value::highest, slides, automatedBandsVersion,
        [](const Effect& effect) {
            const auto* found = std::get_if<Eq>(&effect);
            return found ? std::optional((found->bands[band].*member).value()) : std::nullopt;
        },
        [](Effect& effect, int value) {
            if (auto* found = std::get_if<Eq>(&effect))
                found->bands[band].*member = Value::clamped(value);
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
    ofBand<0, &EqBand::frequency>("band.1.frequency", SlideBy::octaves),
    ofBand<0, &EqBand::gain>("band.1.gain", SlideBy::even, 2),
    ofBand<0, &EqBand::q>("band.1.q", SlideBy::octaves, 10),
    ofBand<1, &EqBand::frequency>("band.2.frequency", SlideBy::octaves),
    ofBand<1, &EqBand::gain>("band.2.gain", SlideBy::even, 2),
    ofBand<1, &EqBand::q>("band.2.q", SlideBy::octaves, 10),
    ofBand<2, &EqBand::frequency>("band.3.frequency", SlideBy::octaves),
    ofBand<2, &EqBand::gain>("band.3.gain", SlideBy::even, 2),
    ofBand<2, &EqBand::q>("band.3.q", SlideBy::octaves, 10),
    ofBand<3, &EqBand::frequency>("band.4.frequency", SlideBy::octaves),
    ofBand<3, &EqBand::gain>("band.4.gain", SlideBy::even, 2),
    ofBand<3, &EqBand::q>("band.4.q", SlideBy::octaves, 10),
    ofBand<4, &EqBand::frequency>("band.5.frequency", SlideBy::octaves),
    ofBand<4, &EqBand::gain>("band.5.gain", SlideBy::even, 2),
    ofBand<4, &EqBand::q>("band.5.q", SlideBy::octaves, 10),
    control<&Compressor::threshold>("compressor", "threshold", SlideBy::even),
    control<&Compressor::ratio>("compressor", "ratio", SlideBy::even, 2),
    control<&Compressor::attack>("compressor", "attack_ms", SlideBy::octaves),
    control<&Compressor::release>("compressor", "release_ms", SlideBy::octaves),
    control<&Compressor::gain>("compressor", "gain", SlideBy::even, 2),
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
