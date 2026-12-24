#include "songfile/format/SoundReader.h"

#include "songfile/format/FileWriter.h"
#include "songfile/format/SoundText.h"

#include <limits>
#include <utility>

namespace iconsequence {

namespace {

std::string message(std::string_view start, const FileKind& kind, std::string_view end)
{
    return std::string(start) + std::string(kind.noun) + std::string(end);
}

ControlValue storedValue(JsonValue value)
{
    if (const auto number = value.number())
        return *number;
    if (const auto text = value.text())
        return std::string(*text);
    return UnknownValue{value.compactText()};
}

/// The settings of one sound, and the names of those that were not right.
class SettingsReader {
public:
    SettingsReader(const SoundRules& soundRules, Instrument& instrument) : rules(soundRules), sound(instrument) {}

    void read(JsonValue settings)
    {
        for (const JsonMember& member : settings.members())
            readSetting(member);
        for (const SettingRule& rule : rules.settings)
            sound.controls.try_emplace(rule.id, rule.whenMissing);
    }

    FieldReader::Names repaired;
    FieldReader::Names newer;

private:
    void readSetting(const JsonMember& member)
    {
        const std::string id(member.name);
        if (sound.controls.contains(id)) {
            repaired.push_back(member.name);
            return;
        }
        const SettingRule* rule = rules.find(id);
        if (!rule) {
            newer.push_back(member.name);
            sound.controls.emplace(id, UnknownValue{member.value.compactText()});
            return;
        }
        ControlValue value = storedValue(member.value);
        const SettingFit fit = makeFit(*rule, value);
        if (fit == SettingFit::changed)
            repaired.push_back(member.name);
        if (fit == SettingFit::unknownChoice)
            newer.push_back(member.name);
        sound.controls.emplace(id, std::move(value));
    }

    const SoundRules& rules;
    Instrument& sound;
};

} // namespace

Error damagedFile(const FileKind& kind)
{
    return {ErrorKind::damagedFile, message("This ", kind, " file is damaged and cannot be opened.")};
}

Error tooBigToOpen(const FileKind& kind)
{
    return {ErrorKind::refused, message("This ", kind, " is too big to open.")};
}

Error tooBigToSave(const FileKind& kind)
{
    return {ErrorKind::refused, message("This ", kind, " is too big to save.")};
}

std::optional<JsonTree> readTree(std::string_view text, const FileKind& kind, std::optional<Error>& error)
{
    JsonProblem problem{};
    auto tree = JsonTree::read(text, problem);
    if (!tree)
        error = problem == JsonProblem::tooBig ? tooBigToOpen(kind) : damagedFile(kind);
    return tree;
}

std::optional<Error> readHead(FieldReader& file, const FileKind& kind, FileNotes& notes)
{
    if (file.any("format").text() != kind.format)
        return Error{ErrorKind::notASongFile, message("This is not an iConsequence ", kind, ".")};

    const int version = file.nearest("formatVersion", 0, std::numeric_limits<int>::max()).value_or(0);
    if (version < 1)
        return damagedFile(kind);
    notes.setFileVersion(version);
    if (file.nearest("oldestReader", 1, version).value_or(version) > formatVersion)
        return Error{ErrorKind::newerVersion, message("This ", kind, " needs a newer version of iConsequence.")};
    notes.report.savedBy = file.text("savedBy", 100, "");
    return std::nullopt;
}

Instrument readSound(FieldReader& fields, const std::string& part, std::string_view defaultName,
                     const SoundRules& rules, FileNotes& notes)
{
    Instrument sound;
    sound.name = fields.text("name", longestInstrumentName, defaultName);
    sound.isDrum = fields.flag("drum", false);
    sound.synthVersion = fields.bounded("synthVersion", SynthVersion{1});

    SettingsReader settings(rules, sound);
    settings.read(fields.object("settings"));
    if (sound.synthVersion > rules.newestSynth)
        settings.newer.push_back("synthVersion");
    if (!settings.repaired.empty())
        notes.addRepair(part, listOf(settings.repaired));
    if (!settings.newer.empty())
        notes.addNewer(part, settings.newer);
    return sound;
}

Result<std::string> soundToText(const Instrument& sound, const SoundRules& rules)
{
    auto text = writeFinishedSound(finishedSound(sound, rules), rules);
    if (!text)
        return tooBigToSave(soundFile);
    return std::move(*text);
}

Result<OpenedSound> soundFromText(std::string_view text, const SoundRules& rules)
{
    std::optional<Error> error;
    const auto tree = readTree(text, soundFile, error);
    if (!tree)
        return *error;
    FieldReader file(tree->root(), {"format", "formatVersion", "oldestReader", "savedBy", "sound"});
    FileNotes notes;
    if (const auto refused = readHead(file, soundFile, notes))
        return *refused;
    const JsonValue source = file.object("sound");
    if (!source.exists())
        return damagedFile(soundFile);

    FieldReader fields(source, {"name", "drum", "synthVersion", "settings"});
    Instrument sound = finishedSound(readSound(fields, "The sound", "Instrument", rules, notes), rules);
    notes.add("The file", file);
    notes.add("The sound", fields);
    if (!writeFinishedSound(sound, rules))
        return tooBigToOpen(soundFile);
    return OpenedSound{std::move(sound), std::move(notes.report)};
}

} // namespace iconsequence
