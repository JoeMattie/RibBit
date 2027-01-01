#include "MixerFxTools.h"

#include "../../controls/Workspace.h"
#include "../../mixer/EffectNames.h"
#include "../../mixer/EffectPresets.h"
#include "../../mixer/EffectSettings.h"
#include "../../mixer/OwnEffects.h"
#include "../../synth/NamesInList.h"
#include "../../synth/ToText.h"
#include "core/edit/Command.h"
#include "core/edit/Editor.h"
#include "core/edit/EffectGoalCommands.h"
#include "core/edit/MoveEffect.h"
#include "core/edit/SongCommands.h"
#include "core/model/EffectControls.h"
#include "core/model/EffectGoals.h"
#include "core/model/Racks.h"
#include "core/playback/SilentTracks.h"
#include "songfile/format/EffectText.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence::mcp {

namespace mixer_fx_detail {

struct RackInfo {
    Rack rack;
    const char* name;
    const char* label;
};

constexpr std::array<RackInfo, 6> rackTable{{
    {Rack::tracks, "tracks", "FX 1-8"},
    {Rack::group1, "group1", "1-4"},
    {Rack::group2, "group2", "5-8"},
    {Rack::group3, "group3", "9-12"},
    {Rack::group4, "group4", "13-16"},
    {Rack::master, "master", "Master"},
}};

const char* rackName(Rack rack)
{
    for (const auto& entry : rackTable)
        if (entry.rack == rack)
            return entry.name;
    return "tracks";
}

std::optional<Rack> parseRackName(const juce::String& name)
{
    for (const auto& entry : rackTable)
        if (name == entry.name)
            return entry.rack;
    return std::nullopt;
}

std::optional<int> parseGroupRow(const juce::String& name)
{
    if (name == "group1")
        return 0;
    if (name == "group2")
        return 1;
    if (name == "group3")
        return 2;
    if (name == "group4")
        return 3;
    return std::nullopt;
}

const char* groupName(int row)
{
    static constexpr std::array<const char*, rowCount> names{"group1", "group2", "group3", "group4"};
    return names[static_cast<std::size_t>(row)];
}

const char* groupLabel(int row)
{
    static constexpr std::array<const char*, rowCount> labels{"1-4", "5-8", "9-12", "13-16"};
    return labels[static_cast<std::size_t>(row)];
}

struct EffectLabel {
    const char* kind;
    const char* pedal;
};

EffectLabel labelOf(const Effect& effect)
{
    return std::visit(
        [](const auto& value) -> EffectLabel {
            using Kind = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<Kind, NoEffect>)
                return {"empty", ""};
            else if constexpr (std::is_same_v<Kind, Delay>)
                return {"delay", "Lily Echo"};
            else if constexpr (std::is_same_v<Kind, Reverb>)
                return {"reverb", "Deep Ocean"};
            else if constexpr (std::is_same_v<Kind, TrackFilter>)
                return {"filter", "Hot Toad"};
            else if constexpr (std::is_same_v<Kind, Eq>)
                return {"eq", "Voodoo FX 3000"};
            else if constexpr (std::is_same_v<Kind, Compressor>)
                return {"compressor", "Shark Bite"};
            else if constexpr (std::is_same_v<Kind, TubeDrive>)
                return {"tube_drive", "Hot Rod"};
            else if constexpr (std::is_same_v<Kind, Pumper>)
                return {"pumper", "Dolphin Jumper"};
            else if constexpr (std::is_same_v<Kind, Gate>)
                return {"gate", "The Black"};
            else if constexpr (std::is_same_v<Kind, Tremolo>)
                return {"tremolo", "Milkshake"};
            else if constexpr (std::is_same_v<Kind, Amp>)
                return {"amp", "Grand Touring"};
            else if constexpr (std::is_same_v<Kind, Fuzz>)
                return {"fuzz", "16-Bit Master"};
            else if constexpr (std::is_same_v<Kind, Crusher>)
                return {"crusher", "8-Bit Hero"};
            else if constexpr (std::is_same_v<Kind, Distortion>)
                return {"distortion", "The Wizard"};
            else if constexpr (std::is_same_v<Kind, RingMod>)
                return {"ring_mod", "Final Bell II"};
            else if constexpr (std::is_same_v<Kind, Chorus>)
                return {"chorus", "Couch Co-Op"};
            else if constexpr (std::is_same_v<Kind, Flanger>)
                return {"flanger", "Astro-Matic"};
            else if constexpr (std::is_same_v<Kind, Maximizer>)
                return {"maximizer", "Chick"};
            else if constexpr (std::is_same_v<Kind, TinySpeaker>)
                return {"tiny_speaker", "4xAA"};
            else if constexpr (std::is_same_v<Kind, Stutter>)
                return {"stutter", "Fry Switch"};
            else if constexpr (std::is_same_v<Kind, Vinyl>)
                return {"vinyl", "The Bubbler"};
            else
                return {"unknown", ""};
        },
        effect);
}

const mixer::EffectKind* findKindById(const juce::String& kindId)
{
    for (const auto& kind : mixer::effectKinds())
        if (kindId == labelOf(kind.usual).kind)
            return &kind;
    return nullptr;
}

juce::String goalName(const EffectGoal& goal)
{
    if (std::holds_alternative<ToMaster>(goal))
        return "master";
    if (const auto* group = std::get_if<ToGroup>(&goal))
        return groupName(group->group);
    if (const auto* fx = std::get_if<ToEffect>(&goal))
        return "fx:" + juce::String(fx->place + 1);
    return "master";
}

std::optional<EffectGoal> parseGoal(const juce::String& text, juce::String& error)
{
    if (text == "master")
        return ToMaster{};
    if (const auto row = parseGroupRow(text))
        return ToGroup{*row};
    if (text.startsWith("fx:")) {
        const auto numStr = text.substring(3);
        if (numStr.isNotEmpty() && numStr.containsOnly("0123456789")) {
            const int slot = numStr.getIntValue();
            if (slot >= 1 && slot <= effectPlaceCount)
                return ToEffect{slot - 1};
        }
        error = "Send goal '" + text + "' must be fx:1 through fx:" + juce::String(effectPlaceCount) + ".";
        return std::nullopt;
    }
    error = "Invalid send goal '" + text + "'. Expected 'master', 'group1'-'group4', or 'fx:1'-'fx:8'.";
    return std::nullopt;
}

const juce::NamedValueSet& argsOf(const juce::var& arguments)
{
    static const juce::NamedValueSet empty;
    const auto* obj = arguments.getDynamicObject();
    return obj != nullptr ? obj->getProperties() : empty;
}

juce::String rejectUnknownArgs(const juce::NamedValueSet& args,
                               std::initializer_list<const char*> allowed,
                               bool explainNoTrackPan = false)
{
    for (int i = 0; i < args.size(); ++i) {
        const auto name = args.getName(i).toString();
        const bool ok = std::ranges::any_of(allowed, [&](const char* key) { return name == key; });
        if (!ok) {
            if (explainNoTrackPan && name == "pan")
                return "RibBit mixer tracks do not have a per-track pan control; pan belongs to instruments and "
                       "oscillators.";
            return "Unknown argument '" + name + "'.";
        }
    }
    return {};
}

juce::var makeObjectProperty(const juce::String& description)
{
    auto prop = makeObject();
    prop->setProperty("type", "object");
    prop->setProperty("description", description);
    return toVar(prop);
}

juce::var makeArrayProperty(const juce::String& description)
{
    auto prop = makeObject();
    prop->setProperty("type", "array");
    prop->setProperty("description", description);
    return toVar(prop);
}

void addSlotSelectorSchema(const juce::DynamicObject::Ptr& props,
                           const juce::String& placeKey = "place",
                           const juce::String& rackKey = "rack",
                           const juce::String& slotKey = "slot")
{
    props->setProperty(placeKey,
                       makeIntegerProperty("Flat 0-based effect place (0-47), alternative to rack + slot.", 0,
                                           allEffectPlaceCount - 1));
    props->setProperty(rackKey,
                       makeStringProperty("Target rack.", {"tracks", "group1", "group2", "group3", "group4", "master"}));
    props->setProperty(slotKey, makeIntegerProperty("1-based slot number within the rack (1-8).", 1, groupPlaceCount));
}

struct SlotTarget {
    int place = 0;
    Rack rack = Rack::tracks;
    int slot = 1;
};

std::optional<SlotTarget> parseSlotTarget(const juce::NamedValueSet& args,
                                          juce::String& error,
                                          const juce::Identifier& placeKey = "place",
                                          const juce::Identifier& rackKey = "rack",
                                          const juce::Identifier& slotKey = "slot")
{
    const bool hasPlace = args.contains(placeKey);
    const bool hasRack = args.contains(rackKey);
    const bool hasSlot = args.contains(slotKey);

    if (hasPlace && (hasRack || hasSlot)) {
        error = "Specify either '" + placeKey.toString() + "' or ('" + rackKey.toString() + "' and '" +
                slotKey.toString() + "'), not both.";
        return std::nullopt;
    }
    if (hasPlace) {
        const auto place = getStrictInt(args, placeKey, true, error);
        if (!place)
            return std::nullopt;
        if (!isPlaceOfEffect(*place)) {
            error = "Argument '" + placeKey.toString() + "' must be between 0 and " +
                    juce::String(allEffectPlaceCount - 1) + ".";
            return std::nullopt;
        }
        return SlotTarget{.place = *place, .rack = rackOf(*place), .slot = numberInRack(*place)};
    }
    if (!hasRack || !hasSlot) {
        error = "Provide either '" + placeKey.toString() + "' or both '" + rackKey.toString() + "' and '" +
                slotKey.toString() + "'.";
        return std::nullopt;
    }

    const auto rackStr = getStrictString(args, rackKey, true, error);
    if (!rackStr)
        return std::nullopt;
    const auto rack = parseRackName(*rackStr);
    if (!rack) {
        error = "Invalid rack '" + *rackStr + "'. Expected tracks, group1, group2, group3, group4, or master.";
        return std::nullopt;
    }
    const auto slot = getStrictInt(args, slotKey, true, error);
    if (!slot)
        return std::nullopt;
    const int count = placesIn(*rack);
    if (*slot < 1 || *slot > count) {
        error = "Argument '" + slotKey.toString() + "' must be between 1 and " + juce::String(count) + ".";
        return std::nullopt;
    }
    const int place = firstPlaceOf(*rack) + (*slot - 1);
    return SlotTarget{.place = place, .rack = *rack, .slot = *slot};
}

std::optional<int> parseTrackNumber(const juce::NamedValueSet& args, juce::String& error)
{
    const auto track = getStrictInt(args, "track", true, error);
    if (!track)
        return std::nullopt;
    if (*track < 1 || *track > trackCount) {
        error = "Argument 'track' must be between 1 and " + juce::String(trackCount) + ".";
        return std::nullopt;
    }
    return *track;
}

std::optional<int> parseVolumeRange(const juce::NamedValueSet& args, const juce::Identifier& key, bool required,
                                    juce::String& error)
{
    const auto val = getStrictInt(args, key, required, error);
    if (!val)
        return std::nullopt;
    if (*val < Volume::lowest || *val > Volume::highest) {
        error = "Argument '" + key.toString() + "' must be between " + juce::String(Volume::lowest) + " and " +
                juce::String(Volume::highest) + ".";
        return std::nullopt;
    }
    return *val;
}

std::optional<int> activeFrequencyFloor(const EffectControl& control)
{
    if (control.lowestActive > 0)
        return control.lowestActive;
    if (control.kind == "pumper" && control.setting == "bass_only")
        return PumperBass::lowest;
    if (control.kind == "crusher" && control.setting == "clean_bass")
        return CrusherBass::lowest;
    return std::nullopt;
}

juce::var controlValueToVar(const ControlValue& value)
{
    if (const auto* number = std::get_if<double>(&value))
        return *number;
    if (const auto* text = std::get_if<std::string>(&value))
        return toText(*text);
    return {};
}

juce::DynamicObject::Ptr describeControl(const EffectControl& control, const Effect& defaultEffect)
{
    auto item = makeObject();
    item->setProperty("name", juce::String(std::string(control.setting)));
    if (!control.words.empty()) {
        item->setProperty("type", "enum");
        juce::Array<juce::var> words;
        for (const auto word : control.words)
            words.add(juce::String(std::string(word)));
        item->setProperty("values", words);
    } else if (control.isStepLength) {
        item->setProperty("type", "step_length");
        item->setProperty("min", WobbleSteps::at(control.lowest).inSteps());
        item->setProperty("max", WobbleSteps::at(control.highest).inSteps());
        juce::Array<juce::var> steps;
        for (int i = control.lowest; i <= control.highest; ++i)
            steps.add(WobbleSteps::at(i).inSteps());
        item->setProperty("values", steps);
    } else {
        item->setProperty("type", control.partsInOne == 1 ? "integer" : "number");
        if (control.canBeOff) {
            item->setProperty("canBeOff", true);
            item->setProperty("min", static_cast<double>(control.lowest + 1) / control.partsInOne);
            item->setProperty("max", static_cast<double>(control.highest) / control.partsInOne);
        } else if (const auto floor = activeFrequencyFloor(control)) {
            item->setProperty("canBeOff", true);
            item->setProperty("minActiveHz", *floor);
            item->setProperty("max", control.highest);
        } else {
            item->setProperty("min", static_cast<double>(control.lowest) / control.partsInOne);
            item->setProperty("max", static_cast<double>(control.highest) / control.partsInOne);
        }
        if (control.partsInOne > 1)
            item->setProperty("step", 1.0 / control.partsInOne);
    }
    if (const auto rawDefault = control.valueIn(defaultEffect))
        item->setProperty("defaultValue", controlValueToVar(control.stored(*rawDefault)));
    return item;
}

bool isLiveOnlyControl(const EffectControl& control)
{
    return (control.kind == "reverb" && control.setting == "freeze") ||
           (control.kind == "stutter" && control.setting == "hold");
}

std::optional<int> parseControlValue(const EffectControl& control, const Effect& effect, int place,
                                     const juce::var& raw, juce::String& error)
{
    const juce::String settingName(std::string(control.setting));

    if (isLiveOnlyControl(control)) {
        error = "Parameter '" + settingName +
                "' is a live-only momentary control (not persisted in Song) and cannot be set via "
                "set_effect_parameters.";
        return std::nullopt;
    }

    if (control.setting == "mix" && !mixer::showsRowMix(effect, place)) {
        error = "Mix is only editable on 4-track group and Master racks for this pedal (or on pedals with built-in Mix).";
        return std::nullopt;
    }

    if (!control.words.empty()) {
        if (raw.isBool() && control.words.size() == 2 && control.words[0] == "off" && control.words[1] == "on")
            return static_cast<bool>(raw) ? 1 : 0;
        if (!raw.isString()) {
            juce::StringArray allowed;
            for (const auto word : control.words)
                allowed.add(juce::String(std::string(word)));
            error = "Parameter '" + settingName + "' must be one of: " + allowed.joinIntoString(", ") + ".";
            return std::nullopt;
        }
        const std::string text = raw.toString().toStdString();
        const auto found = std::ranges::find(control.words, text);
        if (found == control.words.end()) {
            juce::StringArray allowed;
            for (const auto word : control.words)
                allowed.add(juce::String(std::string(word)));
            error = "Invalid value '" + raw.toString() + "' for parameter '" + settingName +
                    "'. Allowed: " + allowed.joinIntoString(", ") + ".";
            return std::nullopt;
        }
        return static_cast<int>(found - control.words.begin());
    }

    const auto readFiniteNumber = [&](double& out) -> bool {
        if (raw.isBool() || (!raw.isInt() && !raw.isInt64() && !raw.isDouble())) {
            error = "Parameter '" + settingName + "' must be a number.";
            return false;
        }
        out = static_cast<double>(raw);
        if (!std::isfinite(out)) {
            error = "Parameter '" + settingName + "' must be a finite number.";
            return false;
        }
        return true;
    };

    if (control.isStepLength) {
        double steps = 0.0;
        if (!readFiniteNumber(steps))
            return std::nullopt;
        const double minSteps = WobbleSteps::at(control.lowest).inSteps();
        const double maxSteps = WobbleSteps::at(control.highest).inSteps();
        if (steps < minSteps - 1e-9 || steps > maxSteps + 1e-9) {
            error = "Parameter '" + settingName + "' must be between " + juce::String(minSteps) + " and " +
                    juce::String(maxSteps) + " steps.";
            return std::nullopt;
        }
        return std::clamp(WobbleSteps::nearest(steps).place(), control.lowest, control.highest);
    }

    if (control.canBeOff) {
        if (raw.isString() && raw.toString() == "off")
            return control.lowest;
        double number = 0.0;
        if (!readFiniteNumber(number))
            return std::nullopt;
        const int activeMin = control.lowest + 1;
        if (control.partsInOne == 1 && std::abs(number - std::round(number)) > 1e-9) {
            error = "Parameter '" + settingName + "' must be an integer or 'off'.";
            return std::nullopt;
        }
        const double scaled = number * control.partsInOne;
        if (scaled < activeMin - 1e-6 || scaled > control.highest + 1e-6) {
            error = "Parameter '" + settingName + "' must be 'off' or between " +
                    juce::String(static_cast<double>(activeMin) / control.partsInOne) + " and " +
                    juce::String(static_cast<double>(control.highest) / control.partsInOne) + ".";
            return std::nullopt;
        }
        return std::clamp(static_cast<int>(std::lround(scaled)), activeMin, control.highest);
    }

    if (const auto floor = activeFrequencyFloor(control)) {
        if (raw.isString() && raw.toString() == "off")
            return 0;
        double number = 0.0;
        if (!readFiniteNumber(number))
            return std::nullopt;
        if (std::abs(number - std::round(number)) > 1e-9) {
            error = "Parameter '" + settingName + "' must be an integer (0 for off, or " + juce::String(*floor) + "-" +
                    juce::String(control.highest) + " Hz).";
            return std::nullopt;
        }
        const int hz = static_cast<int>(std::lround(number));
        if (hz == 0)
            return 0;
        if (hz < *floor || hz > control.highest) {
            error = "Parameter '" + settingName + "' must be 0 (off) or between " + juce::String(*floor) + " and " +
                    juce::String(control.highest) + " Hz.";
            return std::nullopt;
        }
        return hz;
    }

    double number = 0.0;
    if (!readFiniteNumber(number))
        return std::nullopt;
    if (control.partsInOne == 1 && std::abs(number - std::round(number)) > 1e-9) {
        error = "Parameter '" + settingName + "' must be an integer.";
        return std::nullopt;
    }
    const double scaled = number * control.partsInOne;
    if (scaled < control.lowest - 1e-6 || scaled > control.highest + 1e-6) {
        error = "Parameter '" + settingName + "' must be between " +
                juce::String(static_cast<double>(control.lowest) / control.partsInOne) + " and " +
                juce::String(static_cast<double>(control.highest) / control.partsInOne) + ".";
        return std::nullopt;
    }
    return std::clamp(static_cast<int>(std::lround(scaled)), control.lowest, control.highest);
}

std::optional<std::string> validateSafeName(const juce::String& raw, const juce::String& argName, juce::String& error)
{
    const auto trimmed = raw.trim();
    if (trimmed.isEmpty()) {
        error = "Argument '" + argName + "' must not be empty.";
        return std::nullopt;
    }
    if (trimmed.length() > NamesInList::longestName) {
        error = "Argument '" + argName + "' must be at most " + juce::String(NamesInList::longestName) + " characters.";
        return std::nullopt;
    }
    if (trimmed.startsWithChar('.')) {
        error = "Argument '" + argName + "' must not start with a dot.";
        return std::nullopt;
    }
    if (trimmed.contains("..") || trimmed.containsChar('/') || trimmed.containsChar('\\')) {
        error = "Argument '" + argName + "' must not contain path separators or '..'.";
        return std::nullopt;
    }
    const std::string utf8 = trimmed.toStdString();
    if (const auto problem = iconsequence::problemWithName(utf8)) {
        switch (*problem) {
        case NameProblem::forbiddenSign:
            error = "Argument '" + argName + "' contains forbidden characters (< > : \" / \\ | ? * or control chars).";
            break;
        case NameProblem::badEnd:
            error = "Argument '" + argName + "' must not end with a dot or space.";
            break;
        case NameProblem::reserved:
            error = "Argument '" + argName + "' uses a reserved system file name.";
            break;
        case NameProblem::hiddenOnMac:
            error = "Argument '" + argName + "' must not begin with '._'.";
            break;
        case NameProblem::tooLong:
            error = "Argument '" + argName + "' is too long.";
            break;
        case NameProblem::empty:
            error = "Argument '" + argName + "' must not be empty.";
            break;
        }
        return std::nullopt;
    }
    return utf8;
}

juce::DynamicObject::Ptr buildTrackPayload(const Song& song, const std::array<bool, trackCount>& silent, int index)
{
    const auto& track = song.tracks[static_cast<std::size_t>(index)];
    juce::Array<juce::var> sends;
    juce::Array<juce::var> sendAmounts;
    for (int fx = 0; fx < effectPlaceCount; ++fx) {
        const int amount = track.sends[static_cast<std::size_t>(fx)].value();
        sendAmounts.add(amount);
        auto sendObj = makeObject();
        sendObj->setProperty("fxSlot", fx + 1);
        sendObj->setProperty("place", fx);
        sendObj->setProperty("amount", amount);
        sends.add(toVar(sendObj));
    }

    auto item = makeObject();
    item->setProperty("track", index + 1);
    item->setProperty("index", index);
    item->setProperty("group", groupName(rowOf(index)));
    item->setProperty("volume", track.volume.value());
    item->setProperty("mute", track.mute);
    item->setProperty("solo", track.solo);
    item->setProperty("silent", silent[static_cast<std::size_t>(index)]);
    item->setProperty("sends", sends);
    item->setProperty("sendAmounts", sendAmounts);
    return item;
}

juce::DynamicObject::Ptr buildGroupPayload(const Song& song, int row)
{
    const auto& group = song.trackGroups[static_cast<std::size_t>(row)];
    int occupied = 0;
    for (const auto& effect : group.effects)
        if (!std::holds_alternative<NoEffect>(effect))
            ++occupied;

    auto item = makeObject();
    item->setProperty("group", groupName(row));
    item->setProperty("index", row);
    item->setProperty("label", groupLabel(row));
    item->setProperty("volume", group.volume.value());
    item->setProperty("mute", group.mute);
    item->setProperty("solo", group.solo);
    item->setProperty("effectCount", occupied);
    return item;
}

juce::DynamicObject::Ptr buildEffectPayload(const ToolContext& ctx, int place)
{
    const auto& song = ctx.editor.song();
    const Effect& effect = effectAt(song, place);
    const Rack rack = rackOf(place);
    const bool empty = std::holds_alternative<NoEffect>(effect);
    const auto label = labelOf(effect);

    auto payload = makeObject();
    payload->setProperty("place", place);
    payload->setProperty("rack", rackName(rack));
    payload->setProperty("slot", numberInRack(place));
    payload->setProperty("isEmpty", empty);
    payload->setProperty("kind", label.kind);
    payload->setProperty("pedalName", label.pedal);
    if (const auto* kindInfo = mixer::kindOf(effect))
        payload->setProperty("displayName", kindInfo->name);
    else
        payload->setProperty("displayName", "");
    payload->setProperty("isOn", isSwitchedOn(effect));
    payload->setProperty("bypassed", !empty && !isSwitchedOn(effect));

    if (rack == Rack::tracks && !empty) {
        const bool onSend = isOnSend(song, place);
        payload->setProperty("routing", onSend ? "send" : "insert");
        if (onSend) {
            if (const auto goal = goalOf(song, place))
                payload->setProperty("sendGoal", goalName(*goal));
        }
    }

    const bool mixActive = !empty && mixer::showsRowMix(effect, place);
    payload->setProperty("supportsMix", mixActive);
    if (const auto mix = rowMixOf(effect); mix && mixActive)
        payload->setProperty("mix", *mix);
    else
        payload->setProperty("mix", juce::var());

    const auto* sc = sidechainOf(effect);
    payload->setProperty("supportsSidechain", sc != nullptr);
    if (sc != nullptr)
        payload->setProperty("sidechainTrack", sc->value());
    else
        payload->setProperty("sidechainTrack", juce::var());

    auto paramsObj = makeObject();
    if (!empty) {
        for (const auto& control : effectControls()) {
            if (isLiveOnlyControl(control))
                continue;
            if (const auto raw = control.valueIn(effect))
                paramsObj->setProperty(juce::String(std::string(control.setting)),
                                       controlValueToVar(control.stored(*raw)));
        }
    }
    payload->setProperty("parameters", toVar(paramsObj));

    if (const auto* pumper = std::get_if<Pumper>(&effect)) {
        if (pumper->customCurve) {
            juce::Array<juce::var> pts;
            for (const auto& pt : pumper->customCurve->active()) {
                auto ptObj = makeObject();
                ptObj->setProperty("x", pt.x.value());
                ptObj->setProperty("y", pt.y.value());
                pts.add(toVar(ptObj));
            }
            payload->setProperty("pumperCurve", pts);
        } else {
            payload->setProperty("pumperCurve", juce::var());
        }
    }

    if (const auto* tremolo = std::get_if<Tremolo>(&effect)) {
        auto stepsObj = makeObject();
        stepsObj->setProperty("patternLength", stepCountOf(tremolo->patternLength));
        juce::Array<juce::var> levels;
        for (const auto& level : tremolo->stepLevels)
            levels.add(level.value());
        stepsObj->setProperty("stepLevels", levels);
        payload->setProperty("tremoloSteps", toVar(stepsObj));
    }

    if (!empty) {
        const mixer::EffectPresets presets(ctx.ownEffects, effect);
        const auto inUse = presets.inUse(song, place, std::nullopt);
        if (inUse.preset) {
            auto presetObj = makeObject();
            presetObj->setProperty("name", toText(inUse.preset->name));
            presetObj->setProperty("source", inUse.preset->isOwn() ? "user" : "factory");
            presetObj->setProperty("folder", inUse.preset->folder.shownName(wordsForPresets));
            presetObj->setProperty("isChanged", inUse.isChanged);
            payload->setProperty("preset", toVar(presetObj));
        } else {
            payload->setProperty("preset", juce::var());
        }
    }

    payload->setProperty("canUndo", ctx.editor.canUndo());
    payload->setProperty("canRedo", ctx.editor.canRedo());
    return payload;
}

std::optional<std::string> parseOptionalUserFolder(const juce::NamedValueSet& args, bool isFactorySource,
                                                   bool rejectDefaults, juce::String& error)
{
    const auto rawFolder = getStrictString(args, "folder", false, error);
    if (error.isNotEmpty())
        return std::nullopt;
    if (!rawFolder)
        return std::nullopt;
    if (isFactorySource) {
        error = "Argument 'folder' cannot be used when source is 'factory'.";
        return std::nullopt;
    }
    if (rawFolder->isEmpty())
        return std::string{};
    const auto safeFolder = validateSafeName(*rawFolder, "folder", error);
    if (!safeFolder)
        return std::nullopt;
    if (rejectDefaults && isSameName(*safeFolder, "Defaults")) {
        error = "Cannot save user presets into the built-in 'Defaults' folder.";
        return std::nullopt;
    }
    return isSameName(*safeFolder, wordsForPresets.mainFolder) ? std::string{} : *safeFolder;
}

std::optional<OwnPresetNumber> findOwnPresetNumber(const OwnEffects::List& list, const OwnPresetId& id)
{
    for (const auto& entry : list.all())
        if (isSamePreset(entry.id(), id))
            return entry.number;
    return std::nullopt;
}

} // namespace mixer_fx_detail

void registerMixerFxTools(ToolRegistry& registry)
{
    registry.registerTool({
        .name = "get_mixer",
        .domain = "mixer_fx",
        .description =
            "Returns full mixer state: master volume, all 16 tracks (volume, mute, solo, silent, FX 1-8 sends), all 4 "
            "track groups (1-4, 5-8, 9-12, 13-16), and FX 1-8 insert/send routing. Note: in RibBit pan belongs to "
            "instruments/oscillators rather than mixer tracks.",
        .inputSchema = makeObjectSchema(),
        .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
            if (const auto err = mixer_fx_detail::rejectUnknownArgs(mixer_fx_detail::argsOf(arguments), {});
                err.isNotEmpty())
                return invalidParams(err);

            const auto& song = ctx.editor.song();
            const auto silent = silentTracks(song);

            juce::Array<juce::var> tracks;
            for (int index = 0; index < trackCount; ++index)
                tracks.add(toVar(mixer_fx_detail::buildTrackPayload(song, silent, index)));

            juce::Array<juce::var> groups;
            for (int row = 0; row < rowCount; ++row)
                groups.add(toVar(mixer_fx_detail::buildGroupPayload(song, row)));

            juce::Array<juce::var> fxRack;
            for (int place = 0; place < effectPlaceCount; ++place) {
                const Effect& effect = song.effects[static_cast<std::size_t>(place)];
                const bool empty = std::holds_alternative<NoEffect>(effect);
                const auto label = mixer_fx_detail::labelOf(effect);
                auto slot = makeObject();
                slot->setProperty("fxSlot", place + 1);
                slot->setProperty("place", place);
                slot->setProperty("isEmpty", empty);
                slot->setProperty("kind", label.kind);
                slot->setProperty("pedalName", label.pedal);
                slot->setProperty("isOn", isSwitchedOn(effect));
                if (!empty) {
                    const bool onSend = isOnSend(song, place);
                    slot->setProperty("routing", onSend ? "send" : "insert");
                    if (onSend) {
                        if (const auto goal = goalOf(song, place))
                            slot->setProperty("sendGoal", mixer_fx_detail::goalName(*goal));
                    }
                }
                fxRack.add(toVar(slot));
            }

            auto payload = makeObject();
            payload->setProperty("masterVolume", song.masterVolume.value());
            payload->setProperty("tracks", tracks);
            payload->setProperty("groups", groups);
            payload->setProperty("fxRack", fxRack);
            return toolOk(payload);
        },
    });

    {
        auto props = makeObject();
        props->setProperty("track", makeIntegerProperty("1-based track number (1-16).", 1, trackCount));
        props->setProperty("volume", makeIntegerProperty("Optional track volume (0-100).", Volume::lowest, Volume::highest));
        props->setProperty("mute", makeBooleanProperty("Optional track mute state."));
        props->setProperty("solo", makeBooleanProperty("Optional track solo state."));

        registry.registerTool({
            .name = "set_track_mix",
            .domain = "mixer_fx",
            .description =
                "Sets track volume (0-100), mute, and/or solo for track 1-16 atomically in one Undo step. Note: pan "
                "belongs to instruments/oscillators in RibBit, not mixer tracks.",
            .inputSchema = makeObjectSchema(props, {"track"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(args, {"track", "volume", "mute", "solo"}, true);
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto track = mixer_fx_detail::parseTrackNumber(args, error);
                if (!track)
                    return invalidParams(error);
                const auto volume = mixer_fx_detail::parseVolumeRange(args, "volume", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto mute = getStrictBool(args, "mute", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto solo = getStrictBool(args, "solo", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                if (!volume && !mute && !solo)
                    return invalidParams("Provide at least one of 'volume', 'mute', or 'solo'.");

                const int trackIndex = *track - 1;
                Command cmd{"Track mix", std::nullopt, [trackIndex, volume, mute, solo](Song& song) -> Status {
                                auto& settings = song.tracks.at(static_cast<std::size_t>(trackIndex));
                                if (volume)
                                    settings.volume = Volume{*volume};
                                if (mute)
                                    settings.mute = *mute;
                                if (solo)
                                    settings.solo = *solo;
                                return Done{};
                            }};
                if (!ctx.workspace.change(cmd))
                    return toolError("Could not update track mix.");

                const auto& song = ctx.editor.song();
                auto payload = mixer_fx_detail::buildTrackPayload(song, silentTracks(song), trackIndex);
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("track", makeIntegerProperty("1-based track number (1-16).", 1, trackCount));
        props->setProperty("fxSlot", makeIntegerProperty("1-based FX rack slot (1-8).", 1, effectPlaceCount));
        props->setProperty("amount", makeIntegerProperty("Send level (0-100).", Volume::lowest, Volume::highest));

        registry.registerTool({
            .name = "set_track_send",
            .domain = "mixer_fx",
            .description = "Sets the send level (0-100) from track 1-16 to FX 1-8 through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"track", "fxSlot", "amount"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(args, {"track", "fxSlot", "amount"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto track = mixer_fx_detail::parseTrackNumber(args, error);
                if (!track)
                    return invalidParams(error);
                const auto fxSlot = getStrictInt(args, "fxSlot", true, error);
                if (!fxSlot)
                    return invalidParams(error);
                if (*fxSlot < 1 || *fxSlot > effectPlaceCount)
                    return invalidParams("Argument 'fxSlot' must be between 1 and " + juce::String(effectPlaceCount) +
                                         ".");
                const auto amount = mixer_fx_detail::parseVolumeRange(args, "amount", true, error);
                if (!amount)
                    return invalidParams(error);

                if (!ctx.workspace.change(setSend(*track - 1, *fxSlot - 1, Volume{*amount})))
                    return toolError("Could not update track send.");

                const auto& song = ctx.editor.song();
                auto payload = mixer_fx_detail::buildTrackPayload(song, silentTracks(song), *track - 1);
                payload->setProperty("fxSlot", *fxSlot);
                payload->setProperty("amount", song.tracks[static_cast<std::size_t>(*track - 1)]
                                                   .sends[static_cast<std::size_t>(*fxSlot - 1)]
                                                   .value());
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("group", makeStringProperty("4-track strip group.", {"group1", "group2", "group3", "group4"}));
        props->setProperty("volume", makeIntegerProperty("Optional group volume (0-100).", Volume::lowest, Volume::highest));
        props->setProperty("mute", makeBooleanProperty("Optional group mute state."));
        props->setProperty("solo", makeBooleanProperty("Optional group solo state."));

        registry.registerTool({
            .name = "set_group_mix",
            .domain = "mixer_fx",
            .description =
                "Sets 4-track group (group1=1-4, group2=5-8, group3=9-12, group4=13-16) volume, mute, and/or solo "
                "atomically in one Undo step.",
            .inputSchema = makeObjectSchema(props, {"group"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(args, {"group", "volume", "mute", "solo"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto groupStr = getStrictString(args, "group", true, error);
                if (!groupStr)
                    return invalidParams(error);
                const auto row = mixer_fx_detail::parseGroupRow(*groupStr);
                if (!row)
                    return invalidParams("Invalid group '" + *groupStr + "'. Expected group1, group2, group3, or group4.");
                const auto volume = mixer_fx_detail::parseVolumeRange(args, "volume", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto mute = getStrictBool(args, "mute", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto solo = getStrictBool(args, "solo", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                if (!volume && !mute && !solo)
                    return invalidParams("Provide at least one of 'volume', 'mute', or 'solo'.");

                const int groupRow = *row;
                Command cmd{"Group mix", std::nullopt, [groupRow, volume, mute, solo](Song& song) -> Status {
                                auto& settings = song.trackGroups.at(static_cast<std::size_t>(groupRow));
                                if (volume)
                                    settings.volume = Volume{*volume};
                                if (mute)
                                    settings.mute = *mute;
                                if (solo)
                                    settings.solo = *solo;
                                return Done{};
                            }};
                if (!ctx.workspace.change(cmd))
                    return toolError("Could not update group mix.");

                auto payload = mixer_fx_detail::buildGroupPayload(ctx.editor.song(), groupRow);
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("volume", makeIntegerProperty("Master volume (0-100).", Volume::lowest, Volume::highest));

        registry.registerTool({
            .name = "set_master_volume",
            .domain = "mixer_fx",
            .description = "Sets the Master strip volume (0-100) through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"volume"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(args, {"volume"}); err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto volume = mixer_fx_detail::parseVolumeRange(args, "volume", true, error);
                if (!volume)
                    return invalidParams(error);

                if (!ctx.workspace.change(setMasterVolume(Volume{*volume})))
                    return toolError("Could not change master volume.");

                auto payload = makeObject();
                payload->setProperty("masterVolume", ctx.editor.song().masterVolume.value());
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("fxSlot", makeIntegerProperty("1-based FX 1-8 slot number.", 1, effectPlaceCount));
        props->setProperty("mode", makeStringProperty("Insert or Send mode.", {"insert", "send"}));
        props->setProperty("goal",
                           makeStringProperty("Optional send destination when mode is 'send': 'master', 'group1'-'group4', "
                                              "or 'fx:1'-'fx:8' (defaults to 'master')."));

        registry.registerTool({
            .name = "set_fx_routing",
            .domain = "mixer_fx",
            .description =
                "Configures an FX 1-8 slot as Insert or Send and sets its send destination (master, group1-group4, or "
                "another send-mode fx:1-fx:8 without cycles) through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"fxSlot", "mode"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(args, {"fxSlot", "mode", "goal"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto fxSlot = getStrictInt(args, "fxSlot", true, error);
                if (!fxSlot)
                    return invalidParams(error);
                if (*fxSlot < 1 || *fxSlot > effectPlaceCount)
                    return invalidParams("Argument 'fxSlot' must be between 1 and " + juce::String(effectPlaceCount) +
                                         ".");
                const auto mode = getStrictString(args, "mode", true, error);
                if (!mode)
                    return invalidParams(error);
                const auto goalStr = getStrictString(args, "goal", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const int place = *fxSlot - 1;
                if (*mode == "insert") {
                    if (goalStr)
                        return invalidParams("Argument 'goal' cannot be set when mode is 'insert'.");
                    if (const auto check = checkInsert(ctx.editor.song(), place); !check)
                        return invalidParams(toText(check.error().message));
                    if (!ctx.workspace.change(putOnInsert(place)))
                        return toolError("Could not switch FX slot to Insert.");
                    return toolOk(mixer_fx_detail::buildEffectPayload(ctx, place));
                }

                if (*mode != "send")
                    return invalidParams("Argument 'mode' must be 'insert' or 'send'.");

                const auto parsedGoal = mixer_fx_detail::parseGoal(goalStr.value_or("master"), error);
                if (!parsedGoal)
                    return invalidParams(error);
                if (const auto check = checkEffectGoal(ctx.editor.song(), place, *parsedGoal); !check)
                    return invalidParams(toText(check.error().message));
                if (!ctx.workspace.change(setEffectGoal(place, *parsedGoal)))
                    return toolError("Could not update FX send routing.");

                return toolOk(mixer_fx_detail::buildEffectPayload(ctx, place));
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("kind", makeStringProperty("Optional pedal kind filter (e.g. 'compressor', 'eq', 'delay')."));

        registry.registerTool({
            .name = "list_available_pedals",
            .domain = "mixer_fx",
            .description =
                "Lists all available RibBit FX pedals (or a single kind) with pedal names, rack eligibility, Mix and "
                "sidechain capabilities, and full parameter schemas.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext&, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(args, {"kind"}); err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto kindFilter = getStrictString(args, "kind", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                if (kindFilter && mixer_fx_detail::findKindById(*kindFilter) == nullptr)
                    return invalidParams("Unknown pedal kind '" + *kindFilter + "'.");

                juce::Array<juce::var> pedals;
                for (const auto& kind : mixer::effectKinds()) {
                    const auto label = mixer_fx_detail::labelOf(kind.usual);
                    if (kindFilter && *kindFilter != label.kind)
                        continue;

                    juce::Array<juce::var> parameters;
                    for (const auto& control : effectControls())
                        if (control.kind == label.kind && !mixer_fx_detail::isLiveOnlyControl(control))
                            parameters.add(toVar(mixer_fx_detail::describeControl(control, kind.usual)));

                    auto item = makeObject();
                    item->setProperty("kind", label.kind);
                    item->setProperty("displayName", kind.name);
                    item->setProperty("pedalName", label.pedal);
                    item->setProperty("allowedInTracksRack", canStandIn(kind.usual, Rack::tracks));
                    item->setProperty("allowedInGroupRack", canStandIn(kind.usual, Rack::group1));
                    item->setProperty("allowedInMasterRack", canStandIn(kind.usual, Rack::master));
                    item->setProperty("defaultRouting", isUsuallyOnSend(kind.usual) ? "send" : "insert");
                    item->setProperty("supportsSidechain", sidechainOf(kind.usual) != nullptr);
                    item->setProperty("supportsStripMix", stripMixOf(kind.usual) != nullptr);
                    item->setProperty("supportsOwnMix",
                                      hasRowMix(kind.usual) && stripMixOf(kind.usual) == nullptr);
                    item->setProperty("parameters", parameters);
                    pedals.add(toVar(item));
                }

                auto payload = makeObject();
                payload->setProperty("pedals", pedals);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        mixer_fx_detail::addSlotSelectorSchema(props);

        registry.registerTool({
            .name = "get_effect",
            .domain = "mixer_fx",
            .description =
                "Reads complete state of an FX slot in tracks (FX 1-8), group1-group4 (4-track strips), or master, "
                "including pedal kind, bypass, Mix, sidechain, routing, all parameters, and current preset.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(args, {"place", "rack", "slot"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto target = mixer_fx_detail::parseSlotTarget(args, error);
                if (!target)
                    return invalidParams(error);

                return toolOk(mixer_fx_detail::buildEffectPayload(ctx, target->place));
            },
        });
    }

    {
        auto props = makeObject();
        mixer_fx_detail::addSlotSelectorSchema(props);
        props->setProperty("kind",
                           makeStringProperty("Pedal kind to place in the slot (see list_available_pedals)."));

        registry.registerTool({
            .name = "add_effect",
            .domain = "mixer_fx",
            .description =
                "Adds or replaces a pedal in any FX slot (tracks FX 1-8, group1-group4 4-track strips, or master) "
                "using canonical RibBit defaults through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"kind"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(args, {"place", "rack", "slot", "kind"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto target = mixer_fx_detail::parseSlotTarget(args, error);
                if (!target)
                    return invalidParams(error);
                const auto kindStr = getStrictString(args, "kind", true, error);
                if (!kindStr)
                    return invalidParams(error);
                const auto* kindInfo = mixer_fx_detail::findKindById(*kindStr);
                if (kindInfo == nullptr)
                    return invalidParams("Unknown pedal kind '" + *kindStr + "'.");
                if (!canStandIn(kindInfo->usual, target->rack))
                    return invalidParams("Pedal '" + *kindStr + "' cannot be placed in the 'tracks' rack (FX 1-8); "
                                         "use group1-group4 or master instead.");

                if (!ctx.workspace.change(setEffectAt(target->place, kindInfo->usual)))
                    return toolError("Could not add pedal to slot.");

                return toolOk(mixer_fx_detail::buildEffectPayload(ctx, target->place));
            },
        });
    }

    {
        auto props = makeObject();
        mixer_fx_detail::addSlotSelectorSchema(props);

        registry.registerTool({
            .name = "remove_effect",
            .domain = "mixer_fx",
            .description = "Removes the pedal from any FX slot (tracks, group1-group4, or master) through the Undo stack.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(args, {"place", "rack", "slot"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto target = mixer_fx_detail::parseSlotTarget(args, error);
                if (!target)
                    return invalidParams(error);
                if (std::holds_alternative<NoEffect>(effectAt(ctx.editor.song(), target->place)))
                    return invalidParams("Target FX slot is already empty.");

                if (!ctx.workspace.change(setEffectAt(target->place, NoEffect{})))
                    return toolError("Could not remove pedal from slot.");

                return toolOk(mixer_fx_detail::buildEffectPayload(ctx, target->place));
            },
        });
    }

    {
        auto props = makeObject();
        mixer_fx_detail::addSlotSelectorSchema(props, "fromPlace", "fromRack", "fromSlot");
        mixer_fx_detail::addSlotSelectorSchema(props, "toPlace", "toRack", "toSlot");

        registry.registerTool({
            .name = "move_effect",
            .domain = "mixer_fx",
            .description =
                "Moves or swaps/reorders pedals between two FX slots within a rack or across racks (preserving "
                "settings, presets, automation references, and FX 1-8 sends/goals) through the Undo stack.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(
                        args, {"fromPlace", "fromRack", "fromSlot", "toPlace", "toRack", "toSlot"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto from = mixer_fx_detail::parseSlotTarget(args, error, "fromPlace", "fromRack", "fromSlot");
                if (!from)
                    return invalidParams(error);
                const auto to = mixer_fx_detail::parseSlotTarget(args, error, "toPlace", "toRack", "toSlot");
                if (!to)
                    return invalidParams(error);

                if (const auto check = checkEffectMove(ctx.editor.song(), from->place, to->place); !check)
                    return invalidParams(toText(check.error().message));
                if (!ctx.workspace.change(moveEffect(from->place, to->place)))
                    return toolError("Could not move pedal.");

                auto payload = makeObject();
                payload->setProperty("from", toVar(mixer_fx_detail::buildEffectPayload(ctx, from->place)));
                payload->setProperty("to", toVar(mixer_fx_detail::buildEffectPayload(ctx, to->place)));
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        mixer_fx_detail::addSlotSelectorSchema(props);
        props->setProperty("bypassed", makeBooleanProperty("True to bypass (switch off) the pedal, false to engage it."));

        registry.registerTool({
            .name = "set_effect_bypass",
            .domain = "mixer_fx",
            .description = "Bypasses or engages a pedal in any FX slot without losing its settings, through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"bypassed"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(args, {"place", "rack", "slot", "bypassed"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto target = mixer_fx_detail::parseSlotTarget(args, error);
                if (!target)
                    return invalidParams(error);
                const auto bypassed = getStrictBool(args, "bypassed", true, error);
                if (!bypassed)
                    return invalidParams(error);
                if (std::holds_alternative<NoEffect>(effectAt(ctx.editor.song(), target->place)))
                    return invalidParams("Cannot bypass an empty FX slot.");

                if (!ctx.workspace.change(switchEffectAt(target->place, !*bypassed)))
                    return toolError("Could not change pedal bypass state.");

                return toolOk(mixer_fx_detail::buildEffectPayload(ctx, target->place));
            },
        });
    }

    {
        auto props = makeObject();
        mixer_fx_detail::addSlotSelectorSchema(props);
        props->setProperty("parameters",
                           mixer_fx_detail::makeObjectProperty(
                               "Map of parameter name to value (see list_available_pedals for names and ranges)."));
        props->setProperty("pumperCurve",
                           mixer_fx_detail::makeArrayProperty(
                               "Optional custom curve for Pumper: array of 2-8 {x, y} points (0-100, sorted by x), or "
                               "null to clear."));
        props->setProperty("tremoloSteps",
                           mixer_fx_detail::makeObjectProperty(
                               "Optional rhythm step config for Tremolo: {patternLength: 4|8|12|16, stepLevels: [16 "
                               "ints 0-100]}."));

        registry.registerTool({
            .name = "set_effect_parameters",
            .domain = "mixer_fx",
            .description =
                "Updates one or more parameters on an occupied FX slot atomically in one Undo step, with strict "
                "validation of parameter names, types, enums, and bounds.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(
                        args, {"place", "rack", "slot", "parameters", "pumperCurve", "tremoloSteps"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto target = mixer_fx_detail::parseSlotTarget(args, error);
                if (!target)
                    return invalidParams(error);

                const Effect current = effectAt(ctx.editor.song(), target->place);
                if (std::holds_alternative<NoEffect>(current))
                    return invalidParams("Cannot set parameters on an empty FX slot.");

                const bool hasParams = args.contains("parameters");
                const bool hasPumperCurve = args.contains("pumperCurve");
                const bool hasTremoloSteps = args.contains("tremoloSteps");
                if (!hasParams && !hasPumperCurve && !hasTremoloSteps)
                    return invalidParams("Provide at least one of 'parameters', 'pumperCurve', or 'tremoloSteps'.");

                Effect updated = current;
                const std::string kindStr = mixer_fx_detail::labelOf(current).kind;
                bool touchedPumperEnvelope = false;

                if (hasParams) {
                    const auto& paramVar = args["parameters"];
                    const auto* paramObj = paramVar.getDynamicObject();
                    if (paramObj == nullptr)
                        return invalidParams("Argument 'parameters' must be an object.");
                    const auto& propsSet = paramObj->getProperties();
                    if (propsSet.isEmpty() && !hasPumperCurve && !hasTremoloSteps)
                        return invalidParams("Argument 'parameters' must not be empty.");

                    for (int i = 0; i < propsSet.size(); ++i) {
                        const auto paramName = propsSet.getName(i).toString();
                        const auto controlIndex = findEffectControl(kindStr, paramName.toStdString());
                        if (!controlIndex)
                            return invalidParams("Unknown parameter '" + paramName + "' for pedal '" +
                                                 juce::String(kindStr) + "'.");
                        const auto& control = effectControls()[*controlIndex];
                        const auto parsed =
                            mixer_fx_detail::parseControlValue(control, updated, target->place, propsSet.getValueAt(i),
                                                               error);
                        if (!parsed)
                            return invalidParams(error);
                        control.write(updated, *parsed);
                        if (kindStr == "pumper" &&
                            (paramName == "attack" || paramName == "hold" || paramName == "release" ||
                             paramName == "shape"))
                            touchedPumperEnvelope = true;
                    }
                }

                if (touchedPumperEnvelope && !hasPumperCurve) {
                    if (auto* pumper = std::get_if<Pumper>(&updated))
                        pumper->customCurve.reset();
                }

                if (hasPumperCurve) {
                    auto* pumper = std::get_if<Pumper>(&updated);
                    if (pumper == nullptr)
                        return invalidParams("Argument 'pumperCurve' is only valid for a 'pumper' pedal.");
                    const auto& curveVar = args["pumperCurve"];
                    if (curveVar.isVoid()) {
                        pumper->customCurve.reset();
                    } else if (curveVar.isArray()) {
                        const auto* arr = curveVar.getArray();
                        if (arr->size() < static_cast<int>(pumperCurveMinPoints) ||
                            arr->size() > static_cast<int>(pumperCurveMaxPoints))
                            return invalidParams("Argument 'pumperCurve' must contain between 2 and 8 points.");
                        PumperCurve curve;
                        int lastX = -1;
                        for (int i = 0; i < arr->size(); ++i) {
                            const auto* ptObj = (*arr)[i].getDynamicObject();
                            if (ptObj == nullptr)
                                return invalidParams("Each pumperCurve point must be an object with integer 'x' and 'y'.");
                            if (const auto ptErr = mixer_fx_detail::rejectUnknownArgs(ptObj->getProperties(), {"x", "y"});
                                ptErr.isNotEmpty())
                                return invalidParams(ptErr);
                            const auto x = getStrictInt(ptObj->getProperties(), "x", true, error);
                            if (!x)
                                return invalidParams(error);
                            const auto y = getStrictInt(ptObj->getProperties(), "y", true, error);
                            if (!y)
                                return invalidParams(error);
                            if (*x < PumperCurveX::lowest || *x > PumperCurveX::highest || *y < PumperCurveY::lowest ||
                                *y > PumperCurveY::highest)
                                return invalidParams("pumperCurve point coordinates must be integers between 0 and 100.");
                            if (*x < lastX)
                                return invalidParams("pumperCurve points must be ordered with non-decreasing x values.");
                            lastX = *x;
                            curve.points[static_cast<std::size_t>(i)] = {PumperCurveX{*x}, PumperCurveY{*y}};
                        }
                        curve.count = static_cast<std::uint8_t>(arr->size());
                        if (!curve.isValid())
                            return invalidParams("Invalid pumperCurve.");
                        pumper->customCurve = curve;
                    } else {
                        return invalidParams("Argument 'pumperCurve' must be an array of {x, y} points or null.");
                    }
                }

                if (hasTremoloSteps) {
                    auto* tremolo = std::get_if<Tremolo>(&updated);
                    if (tremolo == nullptr)
                        return invalidParams("Argument 'tremoloSteps' is only valid for a 'tremolo' pedal.");
                    const auto* stepsObj = args["tremoloSteps"].getDynamicObject();
                    if (stepsObj == nullptr)
                        return invalidParams("Argument 'tremoloSteps' must be an object.");
                    const auto& stepProps = stepsObj->getProperties();
                    if (const auto stepErr =
                            mixer_fx_detail::rejectUnknownArgs(stepProps, {"patternLength", "stepLevels"});
                        stepErr.isNotEmpty())
                        return invalidParams(stepErr);
                    if (!stepProps.contains("patternLength") && !stepProps.contains("stepLevels"))
                        return invalidParams("Argument 'tremoloSteps' must include 'patternLength' and/or 'stepLevels'.");
                    if (stepProps.contains("patternLength")) {
                        const auto len = getStrictInt(stepProps, "patternLength", true, error);
                        if (!len)
                            return invalidParams(error);
                        const auto parsedLen = tremoloPatternLengthFrom(*len);
                        if (!parsedLen)
                            return invalidParams("tremoloSteps.patternLength must be 4, 8, 12, or 16.");
                        tremolo->patternLength = *parsedLen;
                    }
                    if (stepProps.contains("stepLevels")) {
                        const auto& levelsVar = stepProps["stepLevels"];
                        if (!levelsVar.isArray() ||
                            levelsVar.getArray()->size() != static_cast<int>(tremoloStepCount))
                            return invalidParams("tremoloSteps.stepLevels must be an array of 16 integers (0-100).");
                        const auto* arr = levelsVar.getArray();
                        for (std::size_t i = 0; i < tremoloStepCount; ++i) {
                            const auto& entry = (*arr)[static_cast<int>(i)];
                            if (entry.isBool() || (!entry.isInt() && !entry.isInt64()))
                                return invalidParams("Each tremoloSteps.stepLevels value must be an integer (0-100).");
                            const auto val = static_cast<juce::int64>(entry);
                            if (val < TremoloStepLevel::lowest || val > TremoloStepLevel::highest)
                                return invalidParams("Each tremoloSteps.stepLevels value must be between 0 and 100.");
                            tremolo->stepLevels[i] = TremoloStepLevel{static_cast<int>(val)};
                        }
                    }
                }

                if (!ctx.workspace.change(setEffectAt(target->place, updated)))
                    return toolError("Could not update pedal parameters.");

                return toolOk(mixer_fx_detail::buildEffectPayload(ctx, target->place));
            },
        });
    }

    {
        auto props = makeObject();
        mixer_fx_detail::addSlotSelectorSchema(props);
        props->setProperty("mix", makeIntegerProperty("Dry/wet Mix percentage (0-100).", EffectMix::lowest, EffectMix::highest));

        registry.registerTool({
            .name = "set_effect_mix",
            .domain = "mixer_fx",
            .description =
                "Sets dry/wet Mix (0-100%) on a pedal slot where Mix is supported (all Mix-capable pedals on "
                "group1-group4 and master; built-in Mix pedals Compressor, Ring Mod, Chorus, Flanger, Vinyl in any rack) "
                "through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"mix"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(args, {"place", "rack", "slot", "mix"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto target = mixer_fx_detail::parseSlotTarget(args, error);
                if (!target)
                    return invalidParams(error);
                const auto mix = getStrictInt(args, "mix", true, error);
                if (!mix)
                    return invalidParams(error);
                if (*mix < EffectMix::lowest || *mix > EffectMix::highest)
                    return invalidParams("Argument 'mix' must be between " + juce::String(EffectMix::lowest) + " and " +
                                         juce::String(EffectMix::highest) + ".");

                Effect updated = effectAt(ctx.editor.song(), target->place);
                if (std::holds_alternative<NoEffect>(updated))
                    return invalidParams("Cannot set Mix on an empty FX slot.");
                if (!mixer::showsRowMix(updated, target->place))
                    return invalidParams("Pedal '" + juce::String(mixer_fx_detail::labelOf(updated).kind) +
                                         "' in rack '" + mixer_fx_detail::rackName(target->rack) +
                                         "' does not have an editable Mix control.");

                const auto* mixControl = mixer::controlOf(updated, "mix");
                if (mixControl == nullptr)
                    return invalidParams("Pedal does not have a Mix control.");
                mixControl->write(updated, *mix);

                if (!ctx.workspace.change(setEffectAt(target->place, updated)))
                    return toolError("Could not update pedal Mix.");

                return toolOk(mixer_fx_detail::buildEffectPayload(ctx, target->place));
            },
        });
    }

    {
        auto props = makeObject();
        mixer_fx_detail::addSlotSelectorSchema(props);
        props->setProperty("sidechainTrack",
                           makeIntegerProperty("Sidechain source track: 0 for off, or 1-16 for Track 1-16.",
                                               Sidechain::lowest, Sidechain::highest));

        registry.registerTool({
            .name = "set_effect_sidechain",
            .domain = "mixer_fx",
            .description =
                "Configures sidechain source track routing (0=off, 1-16=Track 1-16) on sidechain-capable pedals "
                "(compressor, pumper, gate, filter) through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"sidechainTrack"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err =
                        mixer_fx_detail::rejectUnknownArgs(args, {"place", "rack", "slot", "sidechainTrack"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto target = mixer_fx_detail::parseSlotTarget(args, error);
                if (!target)
                    return invalidParams(error);
                const auto scTrack = getStrictInt(args, "sidechainTrack", true, error);
                if (!scTrack)
                    return invalidParams(error);
                if (*scTrack < Sidechain::lowest || *scTrack > Sidechain::highest)
                    return invalidParams("Argument 'sidechainTrack' must be between 0 (off) and " +
                                         juce::String(Sidechain::highest) + ".");

                Effect updated = effectAt(ctx.editor.song(), target->place);
                if (std::holds_alternative<NoEffect>(updated))
                    return invalidParams("Cannot set sidechain on an empty FX slot.");
                Sidechain* sc = sidechainOf(updated);
                if (sc == nullptr)
                    return invalidParams("Pedal '" + juce::String(mixer_fx_detail::labelOf(updated).kind) +
                                         "' does not support sidechain routing.");

                *sc = Sidechain{*scTrack};
                if (!ctx.workspace.change(setEffectAt(target->place, updated)))
                    return toolError("Could not update pedal sidechain routing.");

                return toolOk(mixer_fx_detail::buildEffectPayload(ctx, target->place));
            },
        });
    }

    {
        auto props = makeObject();
        mixer_fx_detail::addSlotSelectorSchema(props);
        props->setProperty("kind",
                           makeStringProperty("Pedal kind (alternative to specifying a slot via rack+slot or place)."));
        props->setProperty("source", makeStringProperty("Optional preset source filter.", {"all", "factory", "user"}));
        props->setProperty("folder", makeStringProperty("Optional user folder filter (empty or 'My presets' for root)."));

        registry.registerTool({
            .name = "list_effect_presets",
            .domain = "mixer_fx",
            .description =
                "Lists factory and user presets (and available folders) for a pedal kind or occupied FX slot.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(
                        args, {"place", "rack", "slot", "kind", "source", "folder"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const bool hasSlotArgs = args.contains("place") || args.contains("rack") || args.contains("slot");
                const bool hasKindArg = args.contains("kind");
                if (hasSlotArgs == hasKindArg)
                    return invalidParams("Provide either 'kind' or a slot selector ('place' or 'rack'+'slot'), not both.");

                Effect referenceEffect;
                std::optional<int> slotPlace;
                if (hasKindArg) {
                    const auto kindStr = getStrictString(args, "kind", true, error);
                    if (!kindStr)
                        return invalidParams(error);
                    const auto* kindInfo = mixer_fx_detail::findKindById(*kindStr);
                    if (kindInfo == nullptr)
                        return invalidParams("Unknown pedal kind '" + *kindStr + "'.");
                    referenceEffect = kindInfo->usual;
                } else {
                    const auto target = mixer_fx_detail::parseSlotTarget(args, error);
                    if (!target)
                        return invalidParams(error);
                    referenceEffect = effectAt(ctx.editor.song(), target->place);
                    if (std::holds_alternative<NoEffect>(referenceEffect))
                        return invalidParams("Target FX slot is empty.");
                    slotPlace = target->place;
                }

                const auto source = getStrictString(args, "source", false, error).value_or("all");
                if (error.isNotEmpty())
                    return invalidParams(error);
                if (source != "all" && source != "factory" && source != "user")
                    return invalidParams("Argument 'source' must be 'all', 'factory', or 'user'.");

                const auto normalizedFolder =
                    mixer_fx_detail::parseOptionalUserFolder(args, source == "factory", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const mixer::EffectPresets presetCatalog(ctx.ownEffects, referenceEffect);
                const auto label = mixer_fx_detail::labelOf(referenceEffect);

                juce::Array<juce::var> folders;
                for (const auto& folder : presetCatalog.folders()) {
                    auto fObj = makeObject();
                    fObj->setProperty("source", folder.kind == SoundFolder::Kind::own ? "user" : "factory");
                    fObj->setProperty("name", folder.shownName(wordsForPresets));
                    fObj->setProperty("folderKey", toText(folder.name));
                    folders.add(toVar(fObj));
                }

                juce::Array<juce::var> presets;
                for (const auto& preset : presetCatalog.all()) {
                    if (source == "factory" && preset.isOwn())
                        continue;
                    if (source == "user" && !preset.isOwn())
                        continue;
                    if (normalizedFolder) {
                        if (!preset.isOwn() || !isSameName(preset.folder.name, *normalizedFolder))
                            continue;
                    }
                    auto item = makeObject();
                    item->setProperty("name", toText(preset.name));
                    item->setProperty("source", preset.isOwn() ? "user" : "factory");
                    item->setProperty("folder", preset.folder.shownName(wordsForPresets));
                    item->setProperty("folderKey", toText(preset.folder.name));
                    item->setProperty("purpose", toText(preset.purpose));
                    presets.add(toVar(item));
                }

                auto payload = makeObject();
                payload->setProperty("kind", label.kind);
                payload->setProperty("pedalName", label.pedal);
                payload->setProperty("folders", folders);
                payload->setProperty("presets", presets);
                if (slotPlace) {
                    const auto inUse = presetCatalog.inUse(ctx.editor.song(), *slotPlace, std::nullopt);
                    if (inUse.preset) {
                        auto active = makeObject();
                        active->setProperty("name", toText(inUse.preset->name));
                        active->setProperty("source", inUse.preset->isOwn() ? "user" : "factory");
                        active->setProperty("folder", inUse.preset->folder.shownName(wordsForPresets));
                        active->setProperty("isChanged", inUse.isChanged);
                        payload->setProperty("inUse", toVar(active));
                    } else {
                        payload->setProperty("inUse", juce::var());
                    }
                }
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        mixer_fx_detail::addSlotSelectorSchema(props);
        props->setProperty("name", makeStringProperty("Preset name to load."));
        props->setProperty("source", makeStringProperty("Optional preset source.", {"factory", "user"}));
        props->setProperty("folder",
                           makeStringProperty("Optional user preset folder (empty or 'My presets' for root)."));

        registry.registerTool({
            .name = "load_effect_preset",
            .domain = "mixer_fx",
            .description =
                "Loads a factory or user preset onto an occupied FX slot through the Undo stack, preserving bypass, "
                "sidechain, and strip Mix.",
            .inputSchema = makeObjectSchema(props, {"name"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(
                        args, {"place", "rack", "slot", "name", "source", "folder"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto target = mixer_fx_detail::parseSlotTarget(args, error);
                if (!target)
                    return invalidParams(error);
                const auto rawName = getStrictString(args, "name", true, error);
                if (!rawName)
                    return invalidParams(error);
                const auto safeName = mixer_fx_detail::validateSafeName(*rawName, "name", error);
                if (!safeName)
                    return invalidParams(error);

                const auto source = getStrictString(args, "source", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                if (source && *source != "factory" && *source != "user")
                    return invalidParams("Argument 'source' must be 'factory' or 'user'.");

                const auto normalizedFolder =
                    mixer_fx_detail::parseOptionalUserFolder(args, source && *source == "factory", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const Effect current = effectAt(ctx.editor.song(), target->place);
                if (std::holds_alternative<NoEffect>(current))
                    return invalidParams("Cannot load a preset onto an empty FX slot.");

                const mixer::EffectPresets catalog(ctx.ownEffects, current);
                std::optional<mixer::EffectPreset> matched;
                for (const auto& preset : catalog.all()) {
                    if (source && *source == "factory" && preset.isOwn())
                        continue;
                    if (source && *source == "user" && !preset.isOwn())
                        continue;
                    if (normalizedFolder) {
                        if (!preset.isOwn() || !isSameName(preset.folder.name, *normalizedFolder))
                            continue;
                    }
                    if (isSameName(preset.name, *safeName)) {
                        matched = preset;
                        break;
                    }
                }

                if (!matched)
                    return toolError("Preset '" + toText(*safeName) + "' was not found for pedal '" +
                                     juce::String(mixer_fx_detail::labelOf(current).kind) + "'.");

                const auto* ownNumber = std::get_if<OwnPresetNumber>(&matched->id);
                const Identity pickedId = ownNumber != nullptr ? ctx.ownEffects.pick(*ownNumber, matched->settings)
                                                               : std::get<Identity>(matched->id);

                if (!ctx.workspace.change(chooseEffectPreset(target->place, matched->settings, pickedId)))
                    return toolError("Could not apply preset to FX slot.");

                return toolOk(mixer_fx_detail::buildEffectPayload(ctx, target->place));
            },
        });
    }

    {
        auto props = makeObject();
        mixer_fx_detail::addSlotSelectorSchema(props);
        props->setProperty("name", makeStringProperty("Safe preset name (no path separators, '..', or leading dots)."));
        props->setProperty("folder",
                           makeStringProperty("Optional user folder name (omitted or empty saves to 'My presets')."));
        props->setProperty("overwrite",
                           makeBooleanProperty("When true, replaces an existing user preset with the same name "
                                               "(defaults to false)."));

        registry.registerTool({
            .name = "save_effect_preset",
            .domain = "mixer_fx",
            .description =
                "Saves the current pedal settings as a user preset under a safely validated name and optional folder, "
                "updating the live preset state and Undo stack.",
            .inputSchema = makeObjectSchema(props, {"name"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = mixer_fx_detail::argsOf(arguments);
                if (const auto err = mixer_fx_detail::rejectUnknownArgs(
                        args, {"place", "rack", "slot", "name", "folder", "overwrite"});
                    err.isNotEmpty())
                    return invalidParams(err);

                juce::String error;
                const auto target = mixer_fx_detail::parseSlotTarget(args, error);
                if (!target)
                    return invalidParams(error);
                const auto rawName = getStrictString(args, "name", true, error);
                if (!rawName)
                    return invalidParams(error);
                const auto safeName = mixer_fx_detail::validateSafeName(*rawName, "name", error);
                if (!safeName)
                    return invalidParams(error);

                const auto parsedFolder = mixer_fx_detail::parseOptionalUserFolder(args, false, true, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto overwrite = getStrictBool(args, "overwrite", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                std::string folderKey = parsedFolder.value_or(std::string{});

                const Effect current = effectAt(ctx.editor.song(), target->place);
                if (std::holds_alternative<NoEffect>(current))
                    return invalidParams("Cannot save a preset from an empty FX slot.");

                auto& list = ctx.ownEffects.of(current);
                if (!folderKey.empty()) {
                    const auto existingFolders = list.folders();
                    const auto foundFolder = std::ranges::find_if(
                        existingFolders, [&](const std::string& each) { return isSameName(each, folderKey); });
                    if (foundFolder == existingFolders.end()) {
                        if (const auto made = list.makeFolder(folderKey); !made)
                            return toolError(toText(made.error().message));
                    } else {
                        folderKey = *foundFolder;
                    }
                }

                const OwnPresetId presetId{*safeName, folderKey};
                const auto existingNumber = mixer_fx_detail::findOwnPresetNumber(list, presetId);

                if (existingNumber && !overwrite.value_or(false))
                    return toolError("A user preset named '" + toText(*safeName) +
                                     "' already exists in this folder. Pass overwrite: true to replace it.");

                const OwnEffects::List::OwnPreset toStore{finishedEffect({*safeName, current}), folderKey};
                if (existingNumber) {
                    if (const auto replaced = list.replace(*existingNumber, toStore); !replaced)
                        return toolError(toText(replaced.error().message));
                } else {
                    if (const auto allowed = list.mayTake(presetId, 0); !allowed)
                        return toolError(toText(allowed.error().message));
                    if (const auto saved = list.save(toStore); !saved)
                        return toolError(toText(saved.error().message));
                }

                if (const auto savedNumber = mixer_fx_detail::findOwnPresetNumber(list, presetId)) {
                    ctx.workspace.change(
                        chooseEffectPreset(target->place, current, ctx.ownEffects.pick(*savedNumber, current)));
                }

                auto payload = mixer_fx_detail::buildEffectPayload(ctx, target->place);
                payload->setProperty("saved", true);
                payload->setProperty("savedName", toText(*safeName));
                payload->setProperty("savedFolder", shownFolderName(folderKey, wordsForPresets));
                payload->setProperty("savedFolderKey", toText(folderKey));
                payload->setProperty("overwritten", existingNumber.has_value());
                return toolOk(payload);
            },
        });
    }
}

} // namespace iconsequence::mcp
