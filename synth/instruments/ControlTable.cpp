// STUB: a first few controls, so that the table can be used. The real set is not decided.
// A choice that is stored as text, such as "square", is not read yet and plays as the default.

#include "synth/instruments/ControlTable.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr std::array<std::string_view, 2> waveforms{"Sine", "Square"};
constexpr auto lastWaveform = static_cast<double>(waveforms.size() - 1);

constexpr std::array<ControlInfo, controlCount> table{{
    {Control::waveform, "waveform", "Waveform", "", 0, lastWaveform, 0, ControlScale::choice, waveforms},
    {Control::volume, "volume", "Volume", "%", 0, 100, 80},
    {Control::pan, "pan", "Pan", "%", -100, 100, 0},
    {Control::glideTime, "glide_time", "Glide", "steps", 0.25, 16, 1, ControlScale::logarithmic},
    {Control::attack, "attack", "Attack", "ms", 1, 5000, 2, ControlScale::logarithmic},
    {Control::release, "release", "Release", "ms", 1, 5000, 50, ControlScale::logarithmic},
}};

constexpr bool tableMatchesList()
{
    for (std::size_t index = 0; index < table.size(); ++index)
        if (table[index].control != static_cast<Control>(index))
            return false;
    return true;
}

static_assert(tableMatchesList(), "Keep the table in the same order as the Control list.");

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

InstrumentSound::InstrumentSound(const Instrument& instrument)
{
    for (std::size_t index = 0; index < table.size(); ++index)
        values[index] = static_cast<float>(table[index].defaultValue);
    for (const auto& [id, value] : instrument.controls) {
        const auto control = findControl(id);
        const auto* number = std::get_if<double>(&value);
        if (control && number && std::isfinite(*number)) {
            const ControlInfo& info = controlInfo(*control);
            values[static_cast<std::size_t>(*control)] =
                static_cast<float>(std::clamp(*number, info.lowest, info.highest));
        }
    }
}

} // namespace iconsequence
