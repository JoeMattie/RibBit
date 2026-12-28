#include "songfile/format/WaveNames.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <variant>

namespace iconsequence {

namespace {

constexpr const char* waveSetting = "waveform";
constexpr const char* widthSetting = "width";
constexpr std::string_view pulse = "pulse";

struct OldPulse {
    std::string_view name;
    double width;
};

/// From wide to narrow.
constexpr std::array<OldPulse, 4> oldPulses{{{"square", 50}, {"pulse_25", 25}, {"pulse_12", 12.5}, {"pulse_6", 6.25}}};
constexpr double usualWidth = oldPulses.front().width;

/// In the middle between two, it is the wider one. That must stay so, or songs would change their sound.
const OldPulse& nearestTo(double width)
{
    return *std::ranges::min_element(oldPulses, {}, [=](const OldPulse& old) { return std::abs(old.width - width); });
}

const OldPulse* findOldPulse(std::string_view wave)
{
    const auto found = std::ranges::find(oldPulses, wave, &OldPulse::name);
    return found == oldPulses.end() ? nullptr : &*found;
}

/// The name of the wave, or nothing when there is none.
std::string_view waveOf(const SoundSettings& settings)
{
    const auto wave = settings.find(waveSetting);
    const auto* name = wave == settings.end() ? nullptr : std::get_if<std::string>(&wave->second);
    return name ? *name : std::string_view();
}

bool isKnown(std::string_view wave, const SoundRules& rules)
{
    const SettingRule* rule = rules.find(waveSetting);
    return rule && std::ranges::find(rule->choices, wave) != rule->choices.end();
}

/// Whether the wave is one whose width has a name of its own.
bool hasOwnName(std::string_view wave, const SoundRules& rules)
{
    return wave != pulse && std::ranges::find(rules.wavesWithWidth, wave) != rules.wavesWithWidth.end();
}

constexpr std::string_view endOfWidthName = "_width";

std::string widthNameOf(std::string_view wave)
{
    return std::string(wave).append(endOfWidthName);
}

bool isWidthOfWave(std::string_view name, const SoundRules& rules)
{
    if (!name.ends_with(endOfWidthName))
        return false;
    const std::string_view wave = name.substr(0, name.size() - endOfWidthName.size());
    return hasOwnName(wave, rules) || std::ranges::find(rules.wavesWithoutWidth, wave) != rules.wavesWithoutWidth.end();
}

/// Nothing when whoever made the rules does not have it.
const double* widthOf(const SoundSettings& settings)
{
    const auto width = settings.find(widthSetting);
    return width == settings.end() ? nullptr : std::get_if<double>(&width->second);
}

} // namespace

bool isOldPulse(const SettingRule& rule, const ControlValue& value)
{
    const auto* name = std::get_if<std::string>(&value);
    return rule.id == waveSetting && name && findOldPulse(*name);
}

const SettingRule* ruleForName(std::string_view nameInFile, const SoundRules& rules)
{
    return rules.find(isWidthOfWave(nameInFile, rules) ? widthSetting : nameInFile);
}

bool isUnusedWidth(std::string_view nameInFile, std::string_view wave, const SoundRules& rules)
{
    if (isWidthOfWave(nameInFile, rules))
        return !hasOwnName(wave, rules) || nameInFile != widthNameOf(wave);
    return nameInFile == widthSetting && rules.find(widthSetting) && wave != pulse && isKnown(wave, rules);
}

void takeWidthOfWave(SoundSettings& settings, const SoundRules& rules)
{
    const std::string_view wave = waveOf(settings);
    if (!hasOwnName(wave, rules))
        return;
    const auto own = settings.extract(widthNameOf(wave));
    settings[widthSetting] = own.empty() ? ControlValue(usualWidth) : own.mapped();
}

void finishWidth(SoundSettings& settings, const SoundRules& rules)
{
    const auto width = settings.find(widthSetting);
    if (width == settings.end() || !rules.find(widthSetting))
        return;
    const std::string_view wave = waveOf(settings);
    if (const OldPulse* old = findOldPulse(wave)) {
        if (&nearestTo(std::get<double>(width->second)) != old)
            width->second = old->width;
        settings[waveSetting] = std::string(pulse);
    } else if (wave != pulse && isKnown(wave, rules) && !hasOwnName(wave, rules)) {
        width->second = usualWidth;
    }
}

WidthInFile widthInFile(const SoundSettings& finished, const SoundRules& rules)
{
    const std::string_view wave = waveOf(finished);
    const double* width = widthOf(finished);
    if (!width || *width == (wave == pulse ? nearestTo(*width).width : usualWidth))
        return WidthInFile::inNameOfWave;
    return hasOwnName(wave, rules) ? WidthInFile::besideOtherWave : WidthInFile::besidePulse;
}

SoundSettings settingsForFile(SoundSettings finished, const SoundRules& rules, bool arpIsPlayed)
{
    const bool keepsArpeggiator = needsArpeggiatorInFile(finished, rules, arpIsPlayed);
    for (const SettingRule& rule : rules.settings) {
        const auto setting = finished.find(rule.id);
        const bool isKept = !rule.leftOutUnlessChanged || (rule.ofArpeggiator && keepsArpeggiator);
        if (!isKept && setting != finished.end() && setting->second == valueWhenLeftOut(rule, arpIsPlayed))
            finished.erase(setting);
    }
    const double* width = widthOf(finished);
    if (!width)
        return finished;
    const WidthInFile place = widthInFile(finished, rules);
    if (place == WidthInFile::besideOtherWave)
        finished.insert_or_assign(widthNameOf(waveOf(finished)), *width);
    if (waveOf(finished) == pulse)
        finished[waveSetting] = std::string(nearestTo(*width).name);
    if (place != WidthInFile::besidePulse)
        finished.erase(widthSetting);
    return finished;
}

} // namespace iconsequence
