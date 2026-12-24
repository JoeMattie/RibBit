#include "synth/instruments/ControlTable.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr std::array<ControlChoice, static_cast<std::size_t>(Waveform::count)> waveforms{{
    {"sine", "Sine"},
    {"square", "Square"},
}};

constexpr double lastOf(std::span<const ControlChoice> choices)
{
    return static_cast<double>(choices.size() - 1);
}

constexpr std::array<ControlInfo, controlCount> table{{
    {Control::waveform, "waveform", "Wave", "", 0, lastOf(waveforms), static_cast<double>(Waveform::square),
     ControlScale::choice, waveforms},
    {Control::attack, "attack", "Attack", "ms", 1, 5000, 1, ControlScale::logarithmic},
    {Control::decay, "decay", "Decay", "ms", 10, 10000, 300, ControlScale::logarithmic},
    {Control::sustain, "sustain", "Sustain", "%", 0, 100, 100},
    {Control::release, "release", "Release", "ms", 10, 10000, 50, ControlScale::logarithmic},
    {Control::volume, "volume", "Volume", "", 0, 2, 1, ControlScale::squared},
    {Control::pan, "pan", "Pan", "%", -100, 100, 0},
    {Control::glideTime, "glide_time", "Glide", "steps", 0.25, 16, 1, ControlScale::logarithmic},
}};

constexpr bool tableMatchesList()
{
    for (std::size_t index = 0; index < table.size(); ++index)
        if (table[index].control != static_cast<Control>(index))
            return false;
    return true;
}

static_assert(tableMatchesList(), "Keep the table in the same order as the Control list.");

double inRange(const ControlInfo& info, double value)
{
    if (!std::isfinite(value))
        return info.defaultValue;
    const double nearest = std::clamp(value, info.lowest, info.highest);
    return info.scale == ControlScale::choice ? std::round(nearest) : nearest;
}

} // namespace

std::span<const ControlInfo> controlTable()
{
    return table;
}

const ControlInfo& controlInfo(Control control)
{
    return table.at(static_cast<std::size_t>(control));
}

std::optional<Control> findControl(std::string_view id)
{
    const auto found = std::ranges::find(table, id, &ControlInfo::id);
    return found == table.end() ? std::nullopt : std::optional(found->control);
}

double valueAt(const ControlInfo& info, double position)
{
    const double range = info.highest - info.lowest;
    switch (info.scale) {
    case ControlScale::linear:
    case ControlScale::choice:
        return inRange(info, info.lowest + range * position);
    case ControlScale::logarithmic:
        return inRange(info, info.lowest * std::pow(info.highest / info.lowest, position));
    case ControlScale::squared:
        return inRange(info, info.lowest + range * position * position);
    }
    return info.defaultValue;
}

double positionOf(const ControlInfo& info, double value)
{
    const double inside = inRange(info, value);
    const double share = (inside - info.lowest) / (info.highest - info.lowest);
    switch (info.scale) {
    case ControlScale::linear:
    case ControlScale::choice:
        return share;
    case ControlScale::logarithmic:
        return std::log(inside / info.lowest) / std::log(info.highest / info.lowest);
    case ControlScale::squared:
        return std::sqrt(share);
    }
    return share;
}

std::optional<double> valueFrom(const ControlInfo& info, const ControlValue& stored)
{
    if (info.scale == ControlScale::choice) {
        const auto* id = std::get_if<std::string>(&stored);
        if (!id)
            return std::nullopt;
        const auto found = std::ranges::find(info.choices, *id, &ControlChoice::id);
        return found == info.choices.end() ? std::nullopt : std::optional(static_cast<double>(found - info.choices.begin()));
    }
    const auto* number = std::get_if<double>(&stored);
    return number && std::isfinite(*number) ? std::optional(inRange(info, *number)) : std::nullopt;
}

ControlValue toStore(const ControlInfo& info, double value)
{
    const double usable = inRange(info, value);
    if (info.scale != ControlScale::choice)
        return usable;
    return std::string(info.choices[static_cast<std::size_t>(usable)].id);
}

InstrumentSound::InstrumentSound(const Instrument& instrument)
{
    for (std::size_t index = 0; index < table.size(); ++index)
        values[index] = static_cast<float>(table[index].defaultValue);
    for (const auto& [id, stored] : instrument.controls)
        if (const auto control = findControl(id))
            if (const auto value = valueFrom(controlInfo(*control), stored))
                values[static_cast<std::size_t>(*control)] = static_cast<float>(*value);
    waveToPlay = &waveTable(static_cast<Waveform>((*this)[Control::waveform]));
}

} // namespace iconsequence
