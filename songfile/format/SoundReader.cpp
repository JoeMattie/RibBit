#include "songfile/format/SoundReader.h"

#include "songfile/format/ArpeggiatorUse.h"
#include "songfile/format/DrawnWaveText.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/FileWriter.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/WaveNames.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace iconsequence {

namespace {

std::string message(std::string_view start, const FileKind& kind, std::string_view end)
{
    return std::string(start) + std::string(kind.noun) + std::string(end);
}

/// The settings of one oscillator, and the names of those that were not right.
class SettingsReader {
public:
    /// The bytes are those of the whole sound so far. They never are more than FileWriter counts, which has the last
    /// word.
    SettingsReader(const SoundRules& soundRules, SoundSettings& settingsToFill, std::size_t& unknownBytesSoFar)
        : rules(soundRules), settings(settingsToFill), unknownBytes(unknownBytesSoFar)
    {
    }

    /// Whether the unknown settings are within the limit. The first oscillator has the list of the others among its
    /// settings, and that goes here.
    bool read(JsonValue source, JsonValue* others = nullptr)
    {
        const std::string_view wave = waveIn(source);
        for (const JsonMember& member : source.members()) {
            if (others && member.name == oscillatorList && !others->exists())
                *others = member.value;
            else if (others && member.name == oscillatorList)
                repaired.add(member.name);
            else if (!isUnusedWidth(member.name, wave, rules) && !readSetting(member))
                return false;
        }
        for (const SettingRule& rule : rules.settings)
            if (!rule.ofArpeggiator)
                settings.try_emplace(rule.id, rule.whenMissing);
        takeWidthOfWave(settings, rules);
        for (const SettingRule& rule : rules.settings)
            if (lacksDrawnWave(settings, rules, rule)) {
                repaired.add(rule.id);
                settings[rule.id] = rule.whenMissing;
            }
        return true;
    }

    void addTo(FileNotes& notes, const std::string& part) const
    {
        if (!repaired.empty())
            notes.addRepair(part, listOf(repaired));
        if (!newer.empty())
            notes.addNewer(part, newer);
    }

    NameList repaired;
    NameList newer;

private:
    /// The wave that the sound will have. It can come after its width.
    std::string_view waveIn(JsonValue source) const
    {
        const SettingRule* rule = rules.find("waveform");
        if (!rule || rule->choices.empty())
            return {};
        const std::string_view whenMissing = std::get<std::string>(rule->whenMissing);
        for (const JsonMember& member : source.members())
            if (member.name == rule->id)
                return member.value.text().value_or(whenMissing);
        return whenMissing;
    }

    bool readSetting(const JsonMember& member)
    {
        if (member.name.size() > mostUnknownBytes)
            return false;
        const std::string id(member.name);
        if (settings.contains(id)) {
            repaired.add(member.name);
            return true;
        }
        if (id == drawnWaveSetting && knowsDrawnWaves(rules))
            if (auto wave = drawnWaveFrom(member.value))
                return keep(id, std::move(*wave));
        const SettingRule* rule = ruleForName(id, rules);
        return rule ? readKnown(*rule, member) : readUnknown(id, member);
    }

    /// Counts it, too.
    bool keep(const std::string& id, ControlValue value)
    {
        unknownBytes += leastBytesInSong(id, value);
        settings.emplace(id, std::move(value));
        return unknownBytes <= mostUnknownBytes;
    }

    bool readKnown(const SettingRule& rule, const JsonMember& member)
    {
        ControlValue value = UnknownValue{};
        if (const auto number = member.value.number()) {
            value = *number;
        } else if (const auto text = member.value.text();
                   text && (!rule.choices.empty() || (rule.canBeOff && *text == settingIsOff))) {
            if (text->size() > mostUnknownBytes)
                return false;
            value = std::string(*text);
        }
        const SettingFit fit = isOldPulse(rule, value) ? SettingFit::fits : makeFit(rule, value);
        if (fit == SettingFit::changed)
            repaired.add(member.name);
        if (fit == SettingFit::unknownChoice) {
            newer.add(member.name);
            unknownBytes += leastBytesInSong(rule.id, value);
        }
        settings.emplace(std::string(member.name), std::move(value));
        return unknownBytes <= mostUnknownBytes;
    }

    bool readUnknown(const std::string& id, const JsonMember& member)
    {
        auto json = member.value.compactText(mostUnknownBytes);
        if (!json)
            return false;
        newer.add(member.name);
        return keep(id, UnknownValue{std::move(*json)});
    }

    const SoundRules& rules;
    SoundSettings& settings;
    std::size_t& unknownBytes;
};

/// The number of the first of the others that a person sees.
constexpr std::size_t firstOther = 2;

/// Reads the list of the others. An oscillator that was never on is null there. Whether the unknown settings of the
/// whole sound are within the limit.
bool readOscillators(JsonValue list, Instrument& sound, const std::string& part, const SoundRules& rules,
                     std::size_t& unknownBytes, FileNotes& notes)
{
    const SoundRules rulesOfOthers = rulesOfOscillator(rules);
    std::size_t index = 0;
    for (const JsonMember& entry : list.members()) {
        const std::string name = part + ", oscillator " + std::to_string(index + firstOther);
        if (index == sound.otherOscillators.size()) {
            notes.addRepair(name, "left out, because a sound has 4 at most");
            break;
        }
        SoundSettings& oscillator = sound.otherOscillators[index++];
        if (entry.value.isNothing())
            continue;
        if (!entry.value.isObject()) {
            notes.addRepair(name, "all of it");
            continue;
        }
        SettingsReader reader(rulesOfOthers, oscillator, unknownBytes);
        if (!reader.read(entry.value))
            return false;
        reader.addTo(notes, name);
    }
    return true;
}

Error notOurs(const FileKind& kind)
{
    return {ErrorKind::notASongFile, message("This is not a " ICONSEQUENCE_PRODUCT_NAME " ", kind, ".")};
}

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

std::optional<Error> problemWithBeginning(std::string_view beginning, const FileKind& kind)
{
    if (beginning.starts_with("\xef\xbb\xbf"))
        beginning.remove_prefix(3);
    beginning.remove_prefix(std::min(beginning.find_first_not_of(" \t\r\n"), beginning.size()));
    if (beginning.empty() || beginning.front() == '{')
        return std::nullopt;
    // A power cut can turn a file into zeros. The person should hear that it was theirs.
    const bool isLost = beginning.find_first_not_of('\0') == std::string_view::npos;
    return isLost ? damagedFile(kind) : notOurs(kind);
}

std::optional<JsonTree> readTree(std::string_view text, const FileKind& kind, std::optional<Error>& error)
{
    JsonProblem problem{};
    auto tree = JsonTree::read(text, problem);
    if (!tree)
        error = problemWithBeginning(text, kind)
                    .value_or(problem == JsonProblem::tooBig ? tooBigToOpen(kind) : damagedFile(kind));
    return tree;
}

std::optional<Error> readHead(FieldReader& file, const FileKind& kind, FileNotes& notes)
{
    if (file.any("format").text() != kind.format)
        return notOurs(kind);

    const int version = file.nearest("formatVersion", 0, std::numeric_limits<int>::max()).value_or(0);
    if (version < 1)
        return damagedFile(kind);
    notes.setFileVersion(version, kind);
    if (file.nearest("oldestReader", 1, version).value_or(version) > kind.version)
        return Error{ErrorKind::newerVersion,
                     message("This ", kind, " needs a newer version of " ICONSEQUENCE_PRODUCT_NAME ".")};
    notes.report.savedBy = file.text("savedBy", 100, "");
    return std::nullopt;
}

std::optional<Instrument> readSound(FieldReader& fields, const std::string& part, std::string_view defaultName,
                                    const SoundRules& rules, FileNotes& notes)
{
    Instrument sound;
    sound.name = fields.text("name", longestInstrumentName, defaultName);
    sound.isDrum = fields.flag("drum", false);
    sound.synthVersion = fields.bounded("synthVersion", SynthVersion{1});

    std::size_t unknownBytes = 0;
    JsonValue others;
    SettingsReader settings(rules, sound.controls, unknownBytes);
    if (!settings.read(fields.object("settings"), &others))
        return std::nullopt;
    if (sound.synthVersion > rules.newestSynth)
        settings.newer.add("synthVersion");
    if (others.exists() && !others.isList())
        settings.repaired.add(oscillatorList);
    settings.addTo(notes, part);
    if (others.isList() && !readOscillators(others, sound, part, rules, unknownBytes, notes))
        return std::nullopt;
    return sound;
}

Status findBrokenSetting(const Instrument& sound)
{
    // One that is over the limit is refused without looking at it.
    const auto isBroken = [](const auto& setting) {
        const auto* unknown = std::get_if<UnknownValue>(&setting.second);
        return unknown && unknown->json.size() <= mostUnknownBytes && !isOneJsonValue(unknown->json);
    };
    if (std::ranges::any_of(sound.controls, isBroken)
        || std::ranges::any_of(sound.otherOscillators, [&](const SoundSettings& oscillator) {
               return std::ranges::any_of(oscillator, isBroken);
           }))
        return Error{ErrorKind::refused, "A setting of the sound \"" + sound.name + "\" is damaged and cannot be saved."};
    return Done{};
}

Result<std::string> soundToText(const Instrument& sound, const SoundRules& rules)
{
    const Instrument finished = finishedSound(sound, rules);
    if (const Status whole = findBrokenSetting(finished); !whole)
        return whole.error();
    auto text = writeFinishedSound(finished, rules);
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
    auto read = readSound(fields, "The sound", "Instrument", rules, notes);
    if (!read)
        return tooBigToOpen(soundFile);
    fillArpeggiator(read->controls, rules, false);
    Instrument sound = finishedSound(std::move(*read), rules);
    if (rules.soundsDifferentNow && rules.soundsDifferentNow(sound, Song{}, 0))
        notes.report.differentSounds.add(sound.name);
    if (rules.bringSoundUpToDate)
        sound = finishedSound(rules.bringSoundUpToDate(std::move(sound)), rules);
    notes.add("The file", file);
    notes.add("The sound", fields);
    if (!writeFinishedSound(sound, rules))
        return tooBigToOpen(soundFile);
    return OpenedSound{std::move(sound), std::move(notes.report)};
}

ReadReport reportOnceSaved(const Instrument& sound, const SoundRules& rules)
{
    const auto text = soundToText(sound, rules);
    auto opened = text ? soundFromText(text.value(), rules) : Result<OpenedSound>{text.error()};
    return opened ? std::move(opened.value().report) : ReadReport{};
}

} // namespace iconsequence
