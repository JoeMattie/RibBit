#include "songfile/format/SoundRules.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace iconsequence {

namespace {

SettingFit makeNumberFit(const SettingRule& rule, ControlValue& value)
{
    if (rule.canBeOff && value == ControlValue(std::string(settingIsOff)))
        return SettingFit::fits;
    const double* number = std::get_if<double>(&value);
    if (!number || std::isnan(*number)) {
        value = rule.whenMissing;
        return SettingFit::changed;
    }
    const double wanted = rule.isStepLength ? WobbleSteps::nearest(*number).inSteps()
        : rule.whole                        ? std::round(*number * rule.partsInOne) / rule.partsInOne
                                            : *number;
    const double allowed = std::clamp(wanted, rule.lowest, rule.highest);
    if (allowed == *number)
        return SettingFit::fits;
    value = allowed;
    return SettingFit::changed;
}

SettingFit makeChoiceFit(const SettingRule& rule, ControlValue& value)
{
    const std::string* choice = std::get_if<std::string>(&value);
    if (!choice) {
        value = rule.whenMissing;
        return SettingFit::changed;
    }
    const bool known = std::ranges::find(rule.choices, *choice) != rule.choices.end();
    return known ? SettingFit::fits : SettingFit::unknownChoice;
}

bool fits(const SettingRule& rule, ControlValue value)
{
    return makeFit(rule, value) == SettingFit::fits;
}

} // namespace

const SettingRule* SoundRules::find(std::string_view id) const
{
    const auto found = std::ranges::find(settings, id, &SettingRule::id);
    return found == settings.end() ? nullptr : &*found;
}

SoundRules rulesOfOscillator(const SoundRules& rules)
{
    SoundRules own = rules;
    std::erase_if(own.settings, [](const SettingRule& rule) { return rule.ofWholeSound; });
    const std::string on = "on";
    own.settings.push_back({.id = std::string(oscillatorSwitch),
                            .choices = {on, std::string(oscillatorIsOff)},
                            .startingValue = on,
                            .whenMissing = on});
    return own;
}

bool isLaterChoice(const SettingRule& rule, const ControlValue& value)
{
    const auto* choice = std::get_if<std::string>(&value);
    return choice && std::ranges::find(rule.laterChoices, *choice) != rule.laterChoices.end();
}

const ControlValue& valueWhenLeftOut(const SettingRule& rule, bool arpIsPlayed)
{
    return rule.ofArpeggiator && !arpIsPlayed ? rule.startingValue : rule.whenMissing;
}

bool needsArpeggiatorInFile(const ControlValues& settings, const SoundRules& rules, bool arpIsPlayed)
{
    return std::ranges::any_of(rules.settings, [&](const SettingRule& rule) {
        const auto setting = settings.find(rule.id);
        return rule.ofArpeggiator && setting != settings.end()
            && setting->second != valueWhenLeftOut(rule, arpIsPlayed);
    });
}

std::optional<std::string> findProblem(const SoundRules& rules)
{
    std::set<std::string_view> ids;
    for (const SettingRule& rule : rules.settings) {
        if (!ids.insert(rule.id).second)
            return "Two controls have the id \"" + rule.id + "\".";
        if (!(rule.lowest <= rule.highest) || !std::isfinite(rule.lowest) || !std::isfinite(rule.highest))
            return "The range of \"" + rule.id + "\" makes no sense.";
        if (!fits(rule, rule.startingValue) || !fits(rule, rule.whenMissing))
            return "A default of \"" + rule.id + "\" is not allowed by its own range or choices.";
        if (rule.leftOutUnlessChanged && !rule.ofArpeggiator && rule.startingValue != rule.whenMissing)
            return "Every new sound would need a newer version number because of its \"" + rule.id + "\".";
        if (rule.id == oscillatorSwitch || rule.id == oscillatorList)
            return "The name \"" + rule.id + "\" is taken.";
    }
    const SettingRule* waves = rules.find("waveform");
    for (const auto* list : {&rules.wavesWithWidth, &rules.wavesWithoutWidth})
        for (const std::string& wave : *list)
            if (!rules.find("width") || !waves || std::ranges::find(waves->choices, wave) == waves->choices.end())
                return "There is no wave \"" + wave + "\" to have a width.";
    return std::nullopt;
}

SettingFit makeFit(const SettingRule& rule, ControlValue& value)
{
    return rule.choices.empty() ? makeNumberFit(rule, value) : makeChoiceFit(rule, value);
}

} // namespace iconsequence
