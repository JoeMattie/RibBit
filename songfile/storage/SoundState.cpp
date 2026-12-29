#include "songfile/storage/SoundState.h"

#include "songfile/format/SoundText.h"
#include "songfile/storage/Disk.h"

#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace iconsequence {

namespace {

std::string textOf(double number)
{
    std::ostringstream text;
    text.imbue(std::locale::classic());
    text << std::setprecision(std::numeric_limits<double>::max_digits10) << number;
    return text.str();
}

std::string textOf(const ControlValue& value)
{
    if (const auto* number = std::get_if<double>(&value))
        return textOf(*number);
    if (const auto* choice = std::get_if<std::string>(&value))
        return '"' + *choice + '"';
    if (const auto* unknown = std::get_if<UnknownValue>(&value))
        return unknown->json;
    const auto& wave = std::get<DrawnWave>(value);
    std::string text = '"' + wave.name + '"';
    for (const auto point : wave.points)
        text += ' ' + std::to_string(point);
    return text;
}

/// One line for each setting that a file without it would not mean, by their ids.
std::string linesFor(const ControlValues& settings, const SoundRules& rules)
{
    std::string lines;
    for (const auto& [id, value] : settings) {
        const SettingRule* rule = rules.find(id);
        if (id != oscillatorSwitch && !(rule && value == rule->whenMissing))
            lines += id + '=' + textOf(value) + '\n';
    }
    return lines;
}

} // namespace

std::string stateOf(const Instrument& sound, const SoundRules& rules)
{
    const Instrument finished = finishedSound(sound, rules);
    std::string lines = finished.isDrum ? "drum\n" : "";
    lines += linesFor(finished.controls, rules);
    const SoundRules rulesOfOthers = rulesOfOscillator(rules);
    for (std::size_t oscillator = 1; oscillator < mostOscillators; ++oscillator)
        if (const ControlValues& settings = settingsOf(finished, oscillator); !settings.empty())
            lines += "oscillator " + std::to_string(oscillator + 1) + (isOn(settings) ? " on\n" : " off\n")
                + linesFor(settings, rulesOfOthers);
    return checksumOf(lines).toText();
}

} // namespace iconsequence
