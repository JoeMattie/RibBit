#include "songfile/format/PulseNames.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <variant>

namespace iconsequence {

namespace {

constexpr const char* waveSetting = "waveform";
constexpr const char* widthSetting = "width";

const ControlValue& pulse()
{
    static const ControlValue name = "pulse";
    return name;
}

struct OldPulse {
    std::string_view name;
    double width;
};

/// From wide to narrow.
constexpr std::array<OldPulse, 4> oldPulses{{{"square", 50}, {"pulse_25", 25}, {"pulse_12", 12.5}, {"pulse_6", 6.25}}};
constexpr double widthOfOthers = oldPulses.front().width;

/// In the middle between two, it is the wider one. That must stay so, or songs would change their sound.
const OldPulse& nearestTo(double width)
{
    return *std::ranges::min_element(oldPulses, {}, [=](const OldPulse& old) { return std::abs(old.width - width); });
}

const OldPulse* findOldPulse(const ControlValue& wave)
{
    const auto* name = std::get_if<std::string>(&wave);
    if (!name)
        return nullptr;
    const auto found = std::ranges::find(oldPulses, *name, &OldPulse::name);
    return found == oldPulses.end() ? nullptr : &*found;
}

bool isKnown(const ControlValue& wave, const SoundRules& rules)
{
    ControlValue copy = wave;
    const SettingRule* rule = rules.find(waveSetting);
    return rule && makeFit(*rule, copy) == SettingFit::fits;
}

} // namespace

bool isOldPulse(const SettingRule& rule, const ControlValue& value)
{
    return rule.id == waveSetting && findOldPulse(value);
}

void finishPulse(SoundSettings& settings, const SoundRules& rules)
{
    const auto wave = settings.find(waveSetting);
    const auto width = settings.find(widthSetting);
    if (wave == settings.end() || width == settings.end() || !rules.find(widthSetting))
        return;
    if (const OldPulse* old = findOldPulse(wave->second)) {
        if (&nearestTo(std::get<double>(width->second)) != old)
            width->second = old->width;
        wave->second = pulse();
    } else if (wave->second != pulse() && isKnown(wave->second, rules)) {
        width->second = widthOfOthers;
    }
}

WaveInFile::WaveInFile(const SoundSettings& settings)
{
    const auto inApp = settings.find(waveSetting);
    const auto setting = settings.find(widthSetting);
    const double* width = setting == settings.end() ? nullptr : std::get_if<double>(&setting->second);
    if (inApp != settings.end())
        wave = inApp->second;
    if (!width) // Whoever made the rules does not have it.
        return;
    if (wave == pulse())
        wave = std::string(nearestTo(*width).name);
    const OldPulse* old = findOldPulse(wave);
    ownWidth = *width != (old ? old->width : widthOfOthers);
    usualWidth = !ownWidth;
}

bool WaveInFile::leavesOut(const std::string& id) const
{
    return usualWidth && id == widthSetting;
}

const ControlValue& WaveInFile::valueOf(const std::string& id, const ControlValue& inApp) const
{
    return id == waveSetting ? wave : inApp;
}

} // namespace iconsequence
