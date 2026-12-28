#include "core/model/EffectControls.h"

#include <algorithm>
#include <array>
#include <variant>

namespace iconsequence {

namespace {

template <typename Kind, typename Value>
Kind kindWith(Value Kind::*);
template <typename Kind, typename Value>
Value valueWith(Value Kind::*);

template <auto member>
constexpr EffectControl control(std::string_view kind, std::string_view setting, SlideBy slides)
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
        }};
}

constexpr std::array<EffectControl, effectControlCount> all{
    control<&Delay::left>("delay", "left", SlideBy::jump),
    control<&Delay::right>("delay", "right", SlideBy::jump),
    control<&Delay::repeats>("delay", "repeats", SlideBy::even),
    control<&Delay::highCut>("delay", "high_cut", SlideBy::octaves),
    control<&Delay::volume>("delay", "volume", SlideBy::even),
    control<&Reverb::length>("reverb", "length_ms", SlideBy::even),
    control<&Reverb::gap>("reverb", "gap_ms", SlideBy::jump),
    control<&Reverb::gapSteps>("reverb", "gap_steps", SlideBy::jump),
    control<&Reverb::lowCut>("reverb", "low_cut", SlideBy::octaves),
    control<&Reverb::highCut>("reverb", "high_cut", SlideBy::octaves),
    control<&Reverb::volume>("reverb", "volume", SlideBy::even),
    control<&TrackFilter::cutoff>("filter", "cutoff", SlideBy::octaves),
    control<&TrackFilter::resonance>("filter", "resonance", SlideBy::even),
};

} // namespace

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
