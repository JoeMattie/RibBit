#include "AutomationText.h"
#include "ControlLayout.h"
#include "ToText.h"
#include "ValueText.h"

#include "../look/SilentTrackText.h"
#include "../mixer/EffectSettings.h"
#include "core/model/EffectControls.h"
#include "core/model/Racks.h"

#include <algorithm>
#include <array>
#include <limits>
#include <string_view>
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

// What the mixer shows for a setting of an effect, in the rack or on Master.
struct SettingInRack {
    const EffectControl& control;
    const mixer::EffectKind& kind;
    const mixer::EffectSetting* slider; // Null for one that has buttons.

    // Empty for the On button of the effect itself, because "FX 3 Filter: Off" says it all. And "band 2 Gain", because
    // each band of an EQ has one.
    juce::String name() const
    {
        const auto parts = juce::StringArray::fromTokens(toText(control.setting), ".", "");
        return (parts[0] == "band" ? "band " + parts[1] + " " : juce::String{}) + nameInBand();
    }

    juce::String nameInBand() const
    {
        if (slider != nullptr)
            return slider->name;
        return control.setting == "on"                   ? ""
               : control.setting == "gap_sync"           ? "Gap sync"
               : control.setting == "sync"               ? "Speed sync"
               : control.setting == "through_zero"       ? "Through zero"
               : control.setting == "follow_notes"      ? "Follow notes"
               : control.setting == "warm"               ? "Warm"
               : control.setting == "steps"              ? "Steps"
               : control.setting == "ping_pong"          ? "Ping-pong"
               : control.setting == "stop"               ? "Stop"
               : control.setting == "freeze"             ? "Freeze"
               : control.setting == "reverse"            ? "Reverse"
               : control.setting == "hold"               ? "Hold"
               : control.setting == "chop"               ? "Chop"
               : control.setting == "slope"              ? "24 dB"
               : control.setting == "shape"              ? "Shape"
               : control.setting == "ball"               ? "Ball"
               : control.setting == "auto_gain"          ? "Auto Gain"
               : control.setting == "mode"               ? "Mode"
               : control.setting == "mix"                ? "Mix"
               : control.setting.ends_with(".part")      ? "Part"
               : control.setting.ends_with(".threshold") ? "Threshold"
                                                         : "Type";
    }

    // Empty for something that only a newer version has.
    std::optional<juce::String> textOf(const ControlValue& stored) const
    {
        const auto value = control.from(stored);
        if (!value)
            return std::nullopt;
        if (slider == nullptr && control.setting == "slope") // A key with 24 dB on it.
            return *value == static_cast<int>(TrackFilter::Slope::of24) ? "On" : "Off";
        if (slider == nullptr) {
            if (control.setting == "mix")
                return juce::String{*value} + "%";
            if (const auto* word = std::get_if<std::string>(&stored)) {
                const auto text = toText(*word).replaceCharacter('_', ' ');
                return text.substring(0, 1).toUpperCase() + text.substring(1);
            }
            return std::nullopt;
        }
        Effect effect = kind.usual;
        control.write(effect, *value);
        return slider->exactText != nullptr ? slider->exactText(effect) : slider->text(slider->read(effect));
    }
};

// Empty for everything else, and for a setting that only a newer version has.
std::optional<SettingInRack> settingInRack(const ControlName& name)
{
    const auto found = name.isOfEffect() ? findEffectControl(name.kind, name.setting) : std::nullopt;
    if (!found)
        return std::nullopt;
    const auto& control = effectControls()[*found];
    const auto& kinds = mixer::effectKinds();
    const auto kind =
        std::ranges::find_if(kinds, [&](const auto& each) { return control.valueIn(each.usual).has_value(); });
    if (kind == kinds.end())
        return std::nullopt;
    return SettingInRack{control, *kind, mixer::sliderFor(control)};
}

// From the top of a strip in the Mixer, where the sends stand above the volume.
std::optional<std::size_t> placeInStrip(const ControlName& name)
{
    if (name.isOfEffect())
        return std::nullopt;
    if (const auto place = placeInRack(name))
        return static_cast<std::size_t>(*place);
    const auto found = std::ranges::find_if(channelSettings, [&](const auto& each) { return name.setting == each.id; });
    if (found == channelSettings.end())
        return std::nullopt;
    return static_cast<std::size_t>(effectPlaceCount + (found - channelSettings.begin()));
}

// Of an effect, as beside the sends and above Master.
juce::String placeText(const ControlName& name)
{
    const auto group = name.group > 0 ? "Tracks " + look::tracksInRow(name.group - 1) + " " : juce::String{};
    return group + (name.owner == Owner::masterEffect ? "Master " : "FX ") + juce::String{name.number};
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
    case Owner::effect:
    case Owner::masterEffect:
    case Owner::groupEffect: {
        const auto inRack = settingInRack(name);
        return placeText(name) + (inRack ? juce::String{" "} + inRack->kind.name : "");
    }
    case Owner::trackGroup:
        return "Tracks " + look::tracksInRow(name.number - 1);
    case Owner::ownInstrument:
    case Owner::ownTrack:
        break; // automationOf() has made numbers of the song from these.
    case Owner::ownTrackGroup:
    case Owner::ownGroupEffect:
        return "All tracks of the pattern"; // The same.
    }
    return "Track " + number + " of the pattern";
}

juce::String settingText(const ControlName& name)
{
    if (const auto* info = infoOf(name))
        return nameOf(*info);
    if (const auto place = placeInRack(name))
        return "Send to FX " + juce::String{*place + 1};
    if (const auto inRack = settingInRack(name))
        return inRack->name();
    if (const auto place = placeInStrip(name); place && name.owner != Owner::instrument)
        return channelSettings.at(*place - effectPlaceCount).name;
    return "a control of a newer version";
}

bool isPercent(const std::optional<ControlName>& name)
{
    if (!name || name->owner == Owner::instrument || name->owner == Owner::ownInstrument || name->isOfEffect())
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
    if (const auto inRack = name ? settingInRack(*name) : std::nullopt)
        if (const auto text = inRack->textOf(stored))
            return *text;
    if (const auto* number = std::get_if<double>(&stored))
        return isPercent(name) ? juce::String(juce::roundToInt(*number)) + "%" : plainText(*number);
    if (const auto* text = std::get_if<std::string>(&stored))
        return toText(*text);
    return "?";
}

// The places of Master stand above its volume, and so do those of four tracks.
int kindOfOwner(Owner owner)
{
    switch (owner) {
    case Owner::instrument:
    case Owner::ownInstrument:
        return 0;
    case Owner::track:
    case Owner::ownTrack:
    case Owner::trackGroup:
    case Owner::ownTrackGroup:
    case Owner::groupEffect:
    case Owner::ownGroupEffect:
        return 1;
    case Owner::effect:
        return 2;
    case Owner::masterEffect:
        return 3;
    case Owner::master:
        break;
    }
    return 4;
}

// Where the control stands among all of them. Those of the whole sound come before its oscillators.
std::tuple<int, int, int, int, std::size_t> placeOf(const std::optional<ControlName>& name)
{
    constexpr int last = std::numeric_limits<int>::max();
    if (!name)
        return {last, 0, 0, 0, 0};
    const auto* info = infoOf(*name);
    const auto inMixer = name->isOfEffect() ? findEffectControl(name->kind, name->setting) : placeInStrip(*name);
    const auto inOwner = info ? static_cast<std::size_t>(info->control) : inMixer.value_or(controlCount);
    // Four tracks together come right behind the last of them, as in the Mixer.
    if (name->owner == Owner::groupEffect)
        return {kindOfOwner(name->owner), name->group * tracksInPattern, 1 + name->number, last, inOwner};
    if (name->owner == Owner::trackGroup)
        return {kindOfOwner(name->owner), name->number * tracksInPattern, 2 + groupPlaceCount, last, inOwner};
    const auto section = info ? synthpage::sectionFromLeft(*info) : last;
    const auto oscillator = info && info->ofWholeSound ? 0 : name->oscillator;
    return {kindOfOwner(name->owner), name->number, oscillator, section, inOwner};
}

juce::String shortNameOf(const SettingInRack& inRack)
{
    const auto name = inRack.nameInBand();
    if (name.isEmpty())
        return "On/Off";
    if (name == "Resonance")
        return "Reso";
    if (name == "Frequency")
        return "Freq";
    if (name == "Direction")
        return "Dir";
    if (name == "Through zero")
        return "Zero";
    if (name == "Feedback")
        return "Fdbk";
    if (name == "Slow down")
        return "Slow";
    if (name == "Follow notes")
        return "Follow";
    if (name == "Loudness")
        return "Loud";
    if (name == "Sweet spot")
        return "Sweet";
    if (name == "Sidechain")
        return "Side";
    if (name == "Bass only" || name == "Bass cut" || name == "Clean bass")
        return "Bass";
    if (name == "Auto Gain")
        return "Auto";
    if (name == "Ping-pong")
        return "Ping";
    return name.replace("High ", "Hi ")
        .replace("Low ", "Lo ")
        .replace("Gap sync", "Sync")
        .replace("Speed sync", "Sync")
        .replace("Threshold", "Thresh");
}

juce::String shortNameOf(const std::optional<ControlName>& name)
{
    const auto* info = name ? infoOf(*name) : nullptr;
    if (const auto place = name ? placeInRack(*name) : std::nullopt)
        return "FX " + juce::String{*place + 1};
    if (const auto inRack = name ? settingInRack(*name) : std::nullopt)
        return shortNameOf(*inRack);
    if (!info)
        return name && placeInStrip(*name) ? settingText(*name) : juce::String{"?"};
    if (info->control == Control::resonance)
        return "Reso";
    return nameOf(*info).upToFirstOccurrenceOf(" ", false, false);
}

// Empty for an effect without Sync.
std::optional<bool> isSynced(const Effect& effect)
{
    if (const auto* reverb = std::get_if<Reverb>(&effect))
        return reverb->gapSync;
    if (const auto* filter = std::get_if<TrackFilter>(&effect))
        return filter->sync;
    if (const auto* pumper = std::get_if<Pumper>(&effect))
        return pumper->sync;
    if (const auto* tremolo = std::get_if<Tremolo>(&effect))
        return tremolo->sync;
    if (const auto* flanger = std::get_if<Flanger>(&effect))
        return flanger->sync;
    if (const auto* ring = std::get_if<RingMod>(&effect))
        return ring->sync;
    if (const auto* distortion = std::get_if<Distortion>(&effect))
        return distortion->sync;
    if (const auto* chorus = std::get_if<Chorus>(&effect))
        return chorus->sync;
    return std::nullopt;
}

// The type of the band of an EQ that this setting belongs to. Empty for all else.
std::optional<ControlName> typeOfBandWith(const ControlName& name)
{
    const auto dot = name.setting.rfind('.');
    if (name.kind != "eq" || dot == std::string::npos)
        return std::nullopt;
    auto type = name;
    type.setting.replace(dot + 1, std::string::npos, "type");
    return type;
}

// A Pass has no Gain, only a Pass has a Slope, only a Shelf has a Shift, and a band that is Off has nothing. What a
// note makes of a band still holds when a later one changes the setting, but which notes play before that one depends
// on where a person starts. So any note of the song that makes such a type counts here.
bool canDoNothing(const ControlName& name, bool (*counts)(const Effect&), const Effect& effect,
                  const ControlChanges& ofThisNote, const Song& song)
{
    if (!counts(effect))
        return true;
    const auto type = typeOfBandWith(name);
    if (!type || ofThisNote.contains(type->text()))
        return false;
    const auto& control = effectControls()[*findEffectControl(type->kind, type->setting)];
    const auto endsIt = [&](const Pattern& pattern, const ControlName& typeInNote) {
        return std::ranges::any_of(pattern.automation, [&, name = typeInNote.text()](const auto& placed) {
            const auto& changes = placed.second.changes;
            const auto change = changes.find(name);
            const auto number = change != changes.end() ? control.from(change->second) : std::nullopt;
            if (!number)
                return false;
            auto after = effect;
            control.write(after, *number);
            return !counts(after);
        });
    };
    if (std::ranges::any_of(song.patterns, [&](const Pattern& pattern) { return endsIt(pattern, *type); }))
        return true;
    if (type->group == 0)
        return false;
    // The own name of an effect of four tracks means these four only where the pattern plays on them.
    const int row = type->group - 1;
    return std::ranges::any_of(song.order, [&](const Column& column) {
        const auto id = column.at(row);
        const auto* pattern = id ? song.findPattern(*id) : nullptr;
        return pattern != nullptr && endsIt(*pattern, type->ownOf(row));
    });
}

// Another effect can stand in the place now, or none. A reverb has two Gaps, and a filter, a pumper and a tremolo have
// two Speeds. Sync chooses one of the two. And the type of a band of an EQ decides what counts. Other notes can switch
// both over, so the words are right in any case.
juce::String whyItDoesNothing(const std::optional<ControlName>& name, const AllEffects& effects,
                              const ControlChanges& changes, const Song& song)
{
    const auto inRack = name ? settingInRack(*name) : std::nullopt;
    const auto place = name ? name->placeOfEffect() : std::nullopt;
    if (!inRack || !place)
        return {};
    const auto& effect = effects.at(static_cast<std::size_t>(*place));
    if (!inRack->control.valueIn(effect))
        return juce::String{"no "} + inRack->kind.name + " in " + placeText(*name) + " now";
    const auto* slider = inRack->slider;
    if (slider == nullptr) {
        if (!name->setting.ends_with(".part"))
            return {};
        auto frequency = *name;
        frequency.setting.replace(frequency.setting.rfind('.') + 1, std::string::npos, "frequency");
        const auto band = settingInRack(frequency);
        return band && band->slider != nullptr && canDoNothing(*name, band->slider->counts, effect, changes, song)
                   ? "not while Type is Off"
                   : juce::String{};
    }
    if (const auto* ring = std::get_if<RingMod>(&effect);
        ring != nullptr && (name->setting == "transpose" || name->setting == "frequency_hz") && !slider->isShown(effect))
        return ring->followNotes ? "only with Follow notes off" : "only with Follow notes on";
    if (const auto synced = isSynced(effect); synced && !slider->isShown(effect))
        return *synced ? "only with Sync off" : "only with Sync on";
    if (!canDoNothing(*name, slider->counts, effect, changes, song))
        return {};
    if (name->kind == "crusher")
        return name->setting == "jitter" ? "only below 48 kHz" : "not at 16 bits and 48 kHz";
    return name->setting.ends_with(".gain") || name->setting.ends_with(".threshold") ? "only with Shelf or Bell"
           : name->setting.ends_with(".slope")                                       ? "only with a Pass"
           : name->setting.ends_with(".shift")                                       ? "only with a Shelf"
                                                                                     : "not while Type is Off";
}

} // namespace

std::vector<ChangeText> textOf(const ControlChanges& changes, const Song& song)
{
    std::vector<std::pair<std::optional<ControlName>, const ControlValue*>> all;
    for (const auto& [text, value] : changes)
        all.emplace_back(ControlName::from(text), &value);
    std::ranges::stable_sort(all, {}, [](const auto& each) { return placeOf(each.first); });

    // As this note leaves them, because it can switch Sync over itself.
    auto effects = allEffectsOf(song);
    for (const auto& [name, value] : all)
        if (const auto inRack = name ? settingInRack(*name) : std::nullopt)
            if (const auto number = inRack->control.from(*value), place = name->placeOfEffect(); number && place)
                inRack->control.write(effects.at(static_cast<std::size_t>(*place)), *number);

    std::vector<ChangeText> texts;
    for (const auto& [name, value] : all) {
        auto control = name ? ownerText(*name) : juce::String{"Something of a newer version"};
        if (const auto setting = name ? settingText(*name) : juce::String{}; setting.isNotEmpty())
            control << ", " << setting;
        texts.push_back({control, valueOf(name, *value, song), name, whyItDoesNothing(name, effects, changes, song)});
    }
    return texts;
}

juce::String nameWithoutValue(const ChangeText& change)
{
    return change.control + (change.name && settingText(*change.name).isEmpty() ? ", On" : "");
}

juce::String inOneLine(const ChangeText& change)
{
    const auto remark = change.remark.isEmpty() ? juce::String{} : " (" + change.remark + ")";
    return change.control + ": " + change.value + remark;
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
