#include "core/model/EffectControls.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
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

constexpr std::array<std::string_view, 2> offAndOn{"off", "on"};
constexpr std::array<std::string_view, 3> filterTypes{"low", "band", "high"}; // As in TrackFilter::Type.

template <const auto& words>
constexpr int lastOf = static_cast<int>(words.size()) - 1;

template <auto member, const auto& words>
constexpr EffectControl choice(std::string_view kind, std::string_view setting)
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueWith(member));
    return {kind, setting, 0, lastOf<words>, SlideBy::jump, 18,
        [](const Effect& effect) {
            const auto* found = std::get_if<Kind>(&effect);
            return found ? std::optional(static_cast<int>(found->*member)) : std::nullopt;
        },
        [](Effect& effect, int value) {
            if (auto* found = std::get_if<Kind>(&effect))
                found->*member = static_cast<Value>(std::clamp(value, 0, lastOf<words>));
        },
        words};
}

constexpr std::array<EffectControl, effectControlCount> all{
    choice<&Delay::isOn, offAndOn>("delay", "on"),
    control<&Delay::left>("delay", "left", SlideBy::jump),
    control<&Delay::right>("delay", "right", SlideBy::jump),
    control<&Delay::repeats>("delay", "repeats", SlideBy::even),
    control<&Delay::highCut>("delay", "high_cut", SlideBy::octaves),
    control<&Delay::volume>("delay", "volume", SlideBy::even),
    choice<&Reverb::isOn, offAndOn>("reverb", "on"),
    control<&Reverb::length>("reverb", "length_ms", SlideBy::even),
    control<&Reverb::gap>("reverb", "gap_ms", SlideBy::jump),
    control<&Reverb::gapSteps>("reverb", "gap_steps", SlideBy::jump),
    choice<&Reverb::gapSync, offAndOn>("reverb", "gap_sync"),
    control<&Reverb::lowCut>("reverb", "low_cut", SlideBy::octaves),
    control<&Reverb::highCut>("reverb", "high_cut", SlideBy::octaves),
    control<&Reverb::volume>("reverb", "volume", SlideBy::even),
    choice<&TrackFilter::isOn, offAndOn>("filter", "on"),
    choice<&TrackFilter::type, filterTypes>("filter", "type"),
    control<&TrackFilter::cutoff>("filter", "cutoff", SlideBy::octaves),
    control<&TrackFilter::resonance>("filter", "resonance", SlideBy::even),
    choice<&Eq::isOn, offAndOn>("eq", "on"),
};

} // namespace

ControlValue EffectControl::stored(int value) const
{
    if (words.empty())
        return static_cast<double>(value);
    return std::string(words[static_cast<std::size_t>(value)]);
}

std::optional<int> EffectControl::from(const ControlValue& stored) const
{
    if (const auto* word = std::get_if<std::string>(&stored)) {
        const auto found = std::ranges::find(words, *word);
        return found == words.end() ? std::nullopt : std::optional(static_cast<int>(found - words.begin()));
    }
    const auto* number = std::get_if<double>(&stored);
    const bool fits = number && words.empty() && *number >= lowest && *number <= highest;
    return fits ? std::optional(static_cast<int>(std::lround(*number))) : std::nullopt;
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
