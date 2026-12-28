#include "AutomationText.h"
#include "ControlLayout.h"
#include "ToText.h"
#include "ValueText.h"

#include <algorithm>
#include <array>
#include <limits>
#include <tuple>
#include <utility>

namespace iconsequence {

namespace {

using Owner = ControlName::Owner;

const ControlInfo* infoOf(const ControlName& name)
{
    if (name.owner != Owner::instrument && name.owner != Owner::ownInstrument)
        return nullptr;
    const auto control = findControl(name.setting);
    return control ? &controlInfo(*control) : nullptr;
}

// "LFO speed", because "Speed" alone would not say of what. An oscillator has a Volume as well.
juce::String nameOf(const ControlInfo& info)
{
    const auto name = toText(info.name);
    if (info.control == Control::soundVolume)
        return name + " of all four";
    if (isOfArpeggiator(info.control) && info.control != Control::arpeggio)
        return "Arp " + name.toLowerCase();
    const auto needsGroup = info.group == "LFO" || info.group == "Sweep" || info.control == Control::filterType;
    return needsGroup ? toText(info.group) + " " + name.toLowerCase() : name;
}

struct ChannelSetting {
    const char *id, *name;
};
constexpr std::array<ChannelSetting, 3> channelSettings{{{"volume", "Volume"}, {"mute", "MUTE"}, {"solo", "SOLO"}}};

// Empty for everything but what a track sends to a place of the rack.
std::optional<int> placeInRack(const ControlName& name)
{
    const auto isOfTrack = name.owner == Owner::track || name.owner == Owner::ownTrack;
    return isOfTrack ? placeOfSend(name.setting) : std::nullopt;
}

// From the top of a strip in the Mixer, where the sends stand above the volume.
std::optional<std::size_t> placeInStrip(const ControlName& name)
{
    if (const auto place = placeInRack(name))
        return static_cast<std::size_t>(*place);
    const auto found = std::ranges::find_if(channelSettings, [&](const auto& each) { return name.setting == each.id; });
    if (found == channelSettings.end())
        return std::nullopt;
    return static_cast<std::size_t>(effectPlaceCount + (found - channelSettings.begin()));
}

juce::String ownerText(const ControlName& name)
{
    const juce::String number{name.number};
    switch (name.owner) {
    case Owner::instrument:
        return "Instrument " + number + (name.oscillator > 1 ? ", oscillator " + juce::String{name.oscillator} : "");
    case Owner::track:
        return "Track " + number;
    case Owner::master:
        return "Master";
    case Owner::ownInstrument:
    case Owner::ownTrack:
        break; // automationOf() has made numbers of the song from these.
    }
    return "Track " + number + " of the pattern";
}

juce::String settingText(const ControlName& name)
{
    if (const auto* info = infoOf(name))
        return nameOf(*info);
    if (const auto place = placeInRack(name))
        return "Send to FX " + juce::String{*place + 1};
    if (const auto place = placeInStrip(name); place && name.owner != Owner::instrument)
        return channelSettings.at(*place - effectPlaceCount).name;
    return "a control of a newer version";
}

bool isPercent(const std::optional<ControlName>& name)
{
    if (!name || name->owner == Owner::instrument || name->owner == Owner::ownInstrument)
        return false;
    return name->setting == "volume" || placeInRack(*name);
}

// "3" and "0.25". It is not known what they count.
juce::String plainText(double number)
{
    const juce::String text{number};
    return text.endsWith(".0") ? text.dropLastCharacters(2) : text;
}

// A note can choose only the wave that somebody has drawn for that oscillator. Empty when it has none, or no name.
std::string nameOfDrawnWave(const ControlName& name, const Song& song)
{
    const auto* sound =
        name.owner == Owner::instrument ? song.findInstrument(InstrumentNumber::clamped(name.number)) : nullptr;
    const auto* wave = sound ? drawnWaveIn(settingsOf(*sound, static_cast<std::size_t>(name.oscillator - 1))) : nullptr;
    return wave ? wave->name : std::string{};
}

juce::String valueOf(const std::optional<ControlName>& name, const ControlValue& stored, const Song& song)
{
    if (const auto* info = name ? infoOf(*name) : nullptr)
        if (const auto value = valueFrom(*info, stored)) {
            const auto isDrawn = info->control == Control::waveform && *value == static_cast<double>(Waveform::drawn);
            const auto drawn = isDrawn ? nameOfDrawnWave(*name, song) : std::string{};
            return drawn.empty() ? longValueText(*info, *value) : toText(drawn);
        }
    if (const auto* number = std::get_if<double>(&stored))
        return isPercent(name) ? juce::String(juce::roundToInt(*number)) + "%" : plainText(*number);
    if (const auto* text = std::get_if<std::string>(&stored))
        return toText(*text);
    return "?";
}

// Where the control stands among all of them. Those of the whole sound come before its oscillators.
std::tuple<int, int, int, int, std::size_t> placeOf(const std::optional<ControlName>& name)
{
    constexpr int last = std::numeric_limits<int>::max();
    if (!name)
        return {last, 0, 0, 0, 0};
    const auto* info = infoOf(*name);
    const auto inOwner = info ? static_cast<std::size_t>(info->control) : placeInStrip(*name).value_or(controlCount);
    const auto isInstrument = name->owner == Owner::instrument || name->owner == Owner::ownInstrument;
    const auto kind = isInstrument ? 0 : name->owner == Owner::master ? 2 : 1;
    const auto section = info ? synthpage::sectionFromLeft(*info) : last;
    return {kind, name->number, info && info->ofWholeSound ? 0 : name->oscillator, section, inOwner};
}

juce::String shortNameOf(const std::optional<ControlName>& name)
{
    const auto* info = name ? infoOf(*name) : nullptr;
    if (const auto place = name ? placeInRack(*name) : std::nullopt)
        return "FX " + juce::String{*place + 1};
    if (!info)
        return name && placeInStrip(*name) ? settingText(*name) : juce::String{"?"};
    if (info->control == Control::resonance)
        return "Reso";
    return nameOf(*info).upToFirstOccurrenceOf(" ", false, false);
}

} // namespace

std::vector<ChangeText> textOf(const ControlChanges& changes, const Song& song)
{
    std::vector<std::pair<std::optional<ControlName>, const ControlValue*>> all;
    for (const auto& [text, value] : changes)
        all.emplace_back(ControlName::from(text), &value);
    std::ranges::stable_sort(all, {}, [](const auto& each) { return placeOf(each.first); });

    std::vector<ChangeText> texts;
    for (const auto& [name, value] : all) {
        const auto control = name ? ownerText(*name) + ", " + settingText(*name)
                                  : juce::String{"Something of a newer version"};
        texts.push_back({control, valueOf(name, *value, song), name});
    }
    return texts;
}

juce::String shortTextOf(const ControlChanges& changes)
{
    if (changes.empty())
        return {};
    if (changes.size() > 1)
        return juce::String{static_cast<int>(changes.size())};
    return shortNameOf(ControlName::from(changes.begin()->first));
}

} // namespace iconsequence
