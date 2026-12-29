#include "songfile/format/AutomationRules.h"

#include "core/model/EffectControls.h"
#include "songfile/format/BandNames.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/FileNotes.h"
#include "songfile/format/JsonTree.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace iconsequence {

namespace {

SettingRule faderRule()
{
    return {.id = "volume", .lowest = Volume::lowest, .highest = Volume::highest, .whole = true};
}

SettingRule switchRule(std::string id)
{
    return {.id = std::move(id), .choices = {"off", "on"}};
}

const SettingRule* ruleOfEffect(const ControlName& name)
{
    static const std::vector<SettingRule> all = [] {
        std::vector<SettingRule> made;
        for (const EffectControl& control : effectControls())
            if (control.isStepLength)
                made.push_back({.id = std::string(control.setting),
                                .lowest = StepLength::shortest().inSteps(),
                                .highest = StepLength::longest().inSteps(), .isStepLength = true});
            else if (control.isOffAtLowest)
                made.push_back({.id = std::string(control.setting),
                                .lowest = static_cast<double>(control.lowest + 1) / control.partsInOne,
                                .highest = static_cast<double>(control.highest) / control.partsInOne, .whole = true,
                                .partsInOne = control.partsInOne, .canBeOff = true});
            else
                made.push_back({.id = std::string(control.setting),
                                .lowest = static_cast<double>(control.lowest) / control.partsInOne,
                                .highest = static_cast<double>(control.highest) / control.partsInOne, .whole = true,
                                .partsInOne = control.partsInOne,
                                .choices = {control.words.begin(), control.words.end()}});
        return made;
    }();
    const auto control = findEffectControl(name.kind, name.setting);
    return control ? &all[*control] : nullptr;
}

bool isOfFourTracks(const ControlName& name)
{
    return name.owner == ControlName::Owner::trackGroup || name.owner == ControlName::Owner::ownTrackGroup;
}

const SettingRule* ruleOfMixer(const ControlName& name)
{
    if (name.isOfEffect())
        return ruleOfEffect(name);
    static const SettingRule volume = faderRule();
    static const SettingRule mute = switchRule("mute");
    static const SettingRule solo = switchRule("solo");
    static const SettingRule send = faderRule(); // For all places.
    if (name.setting == volume.id)
        return &volume;
    if (name.owner == ControlName::Owner::master)
        return nullptr;
    if (placeOfSend(name.setting))
        return isOfFourTracks(name) ? nullptr : &send;
    return name.setting == mute.id ? &mute : name.setting == solo.id ? &solo : nullptr;
}

} // namespace

const SettingRule* ruleForControl(std::string_view text, const SoundRules& rules)
{
    const auto name = ControlName::from(text);
    if (!name)
        return nullptr;
    using Owner = ControlName::Owner;
    const bool isOfInstrument = name->owner == Owner::instrument || name->owner == Owner::ownInstrument;
    if (!isOfInstrument)
        return ruleOfMixer(*name);
    const SettingRule* rule = rules.find(name->setting);
    return rule && rule->ofWholeSound && name->oscillator > 1 ? nullptr : rule;
}

namespace {

/// The version of a song in which a note first could change an effect in this place.
int versionOfPlace(const ControlName& name)
{
    using Owner = ControlName::Owner;
    if (name.owner == Owner::groupEffect || name.owner == Owner::ownGroupEffect)
        return groupEffectsVersion;
    if (name.owner != Owner::masterEffect)
        return automationVersion;
    return name.number > oldMasterPlaceCount ? moreMasterPlacesVersion : automatedMasterEffectsVersion;
}

/// The version of a song in which a note first could change this control.
int versionOfControl(std::string_view text)
{
    const auto name = ControlName::from(text);
    using Owner = ControlName::Owner;
    if (name && name->isOfEffect()) {
        const auto control = findEffectControl(name->kind, name->setting);
        return control ? std::max(effectControls()[*control].songVersion, versionOfPlace(*name)) : automationVersion;
    }
    if (name && isOfFourTracks(*name) && ruleOfMixer(*name))
        return trackGroupsVersion;
    const bool isOfTrack = name && (name->owner == Owner::track || name->owner == Owner::ownTrack);
    return isOfTrack && placeOfSend(name->setting) ? automatedSendsVersion : automationVersion;
}

/// Whether a note turns a tube drive up farther than it could go before.
bool isLouderTubeDrive(std::string_view text, const ControlValue& value)
{
    const auto name = ControlName::from(text);
    const auto* decibels = std::get_if<double>(&value);
    return name && name->isOfEffect() && name->kind == "tube_drive" && name->setting == "volume" && decibels
        && 2 * *decibels > oldTopOfTubeDrive.value();
}

/// Whether a note gives an effect a part of a step, where it could only have whole ones before.
bool isPartOfStep(std::string_view text, const ControlValue& value)
{
    const auto name = ControlName::from(text);
    const auto* steps = std::get_if<double>(&value);
    const auto control = name && name->isOfEffect() ? findEffectControl(name->kind, name->setting) : std::nullopt;
    return control && steps && effectControls()[*control].isStepLength && !StepLength::nearest(*steps).isWhole();
}

} // namespace

int versionOfChange(std::string_view name, const ControlValue& value)
{
    int version = versionOfControl(name);
    if (isLouderTubeDrive(name, value))
        version = std::max(version, louderTubeDriveVersion);
    if (isPartOfStep(name, value))
        version = std::max(version, partsOfStepVersion);
    const auto* word = std::get_if<std::string>(&value);
    return word && isLaterWord(name, *word) ? std::max(version, eqTypesVersion) : version;
}

bool isOfRightKind(const SettingRule& rule, const ControlValue& value)
{
    if (const auto* text = std::get_if<std::string>(&value))
        return !rule.choices.empty() || (rule.canBeOff && *text == settingIsOff);
    return rule.choices.empty() && std::holds_alternative<double>(value);
}

Status findBrokenChange(const Song& song)
{
    for (const Pattern& pattern : song.patterns)
        for (const auto& [position, note] : pattern.automation)
            for (const auto& [control, value] : note.changes) {
                const auto* unknown = std::get_if<UnknownValue>(&value);
                if (unknown && unknown->json.size() <= mostUnknownAutomationBytes && !isOneJsonValue(unknown->json))
                    return Error{ErrorKind::refused, "An automation note in " + patternName(shownNumber(pattern.id)) +
                                                         " is damaged and cannot be saved."};
            }
    return Done{};
}

} // namespace iconsequence
