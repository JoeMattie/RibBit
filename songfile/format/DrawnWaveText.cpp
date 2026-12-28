#include "songfile/format/DrawnWaveText.h"

#include "core/support/Text.h"
#include "songfile/format/JsonWriter.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace iconsequence {

namespace {

constexpr std::string_view waveSetting = "waveform";
constexpr std::string_view nameField = "name";
constexpr std::string_view pointsField = "points";

std::optional<std::vector<std::int16_t>> pointsFrom(JsonValue list)
{
    const std::size_t count = list.members().size();
    if (!list.isList() || count < DrawnWave::fewestPoints || count > DrawnWave::mostPoints)
        return std::nullopt;
    std::vector<std::int16_t> points;
    points.reserve(count);
    for (const JsonMember& member : list.members()) {
        const auto point = member.value.number();
        if (!point || std::abs(*point) > DrawnWave::highest || *point != std::round(*point))
            return std::nullopt;
        points.push_back(static_cast<std::int16_t>(*point));
    }
    return points;
}

} // namespace

bool knowsDrawnWaves(const SoundRules& rules)
{
    const SettingRule* rule = rules.find(waveSetting);
    return rule && std::ranges::find(rule->choices, drawnWaveform) != rule->choices.end();
}

std::optional<DrawnWave> drawnWaveFrom(JsonValue value)
{
    std::optional<std::string_view> name;
    std::optional<std::vector<std::int16_t>> points;
    if (!value.isObject() || value.members().size() != 2)
        return std::nullopt;
    for (const JsonMember& member : value.members()) {
        if (member.name == nameField)
            name = member.value.text();
        else if (member.name == pointsField)
            points = pointsFrom(member.value);
    }
    if (!name || !points || characterCount(*name) > DrawnWave::longestName)
        return std::nullopt;
    return DrawnWave{std::string(*name), std::move(*points)};
}

std::string drawnWaveText(const DrawnWave& wave)
{
    std::string text = "{";
    appendQuoted(text, nameField);
    text += ':';
    appendQuoted(text, wave.name);
    text += ',';
    appendQuoted(text, pointsField);
    text += ":[";
    for (const std::int16_t point : wave.points)
        text += std::to_string(point) + ',';
    if (!wave.points.empty())
        text.pop_back();
    return text + "]}";
}

bool lacksDrawnWave(const ControlValues& settings, const SoundRules& rules, const SettingRule& rule)
{
    if (rule.id != waveSetting || !knowsDrawnWaves(rules) || settings.contains(std::string(drawnWaveSetting)))
        return false;
    const auto wave = settings.find(rule.id);
    return wave != settings.end() && wave->second == ControlValue(std::string(drawnWaveform));
}

} // namespace iconsequence
