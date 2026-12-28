#include "PresetList.h"
#include "ToText.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>

namespace iconsequence {

juce::String SoundFolder::shownName() const
{
    return kind == Kind::song ? thisSong : (kind == Kind::defaults ? "Defaults" : shownFolderName(name));
}

PresetList::PresetList(const std::vector<Preset>& builtIn, OwnPresets& own) : builtInPresets(builtIn), ownPresets(own)
{
}

PresetList::PresetList(const std::vector<Preset>& builtIn, OwnPresets& own, AppContext& context)
    : PresetList(builtIn, own)
{
    songSounds.emplace(context);
}

PresetList PresetList::ofWaves(OwnPresets& own)
{
    return {builtInWaves(), own};
}

std::vector<PresetList::Entry> PresetList::all() const
{
    std::vector<Entry> entries;
    if (songSounds)
        for (const auto& saved : songSounds->all())
            entries.push_back({&saved, "Saved in this song", {SoundFolder::Kind::song}, saved.sound});
    for (const auto& preset : builtInPresets)
        entries.push_back({&preset.sound, preset.purpose, {}});
    for (const auto& folder : ownPresets.folders())
        for (const auto& own : ownPresets.all())
            if (own.folder == folder && isOneOfThese(own))
                entries.push_back({&own.sound, "Your own sound", {SoundFolder::Kind::own, own.folder}, own.number});
    return entries;
}

std::vector<SoundFolder> PresetList::folders() const
{
    const auto hasSound = [this](const std::string& folder) {
        return std::ranges::any_of(ownPresets.all(),
                                   [&](const OwnPreset& own) { return own.folder == folder && isOneOfThese(own); });
    };
    std::vector<SoundFolder> all;
    if (songSounds)
        all.push_back({SoundFolder::Kind::song});
    all.push_back({SoundFolder::Kind::defaults});
    for (auto& name : ownPresets.folders())
        if (!isFolderOfWaves(name) || hasSound(name))
            all.push_back({SoundFolder::Kind::own, std::move(name)});
    return all;
}

bool PresetList::hasOwnFolder(const std::string& name) const
{
    const auto all = folders();
    return std::ranges::find(all, SoundFolder{SoundFolder::Kind::own, name}) != all.end();
}

std::vector<PresetList::Entry> PresetList::soundsIn(const SoundFolder& folder) const
{
    auto entries = all();
    std::erase_if(entries, [&](const Entry& entry) { return entry.folder != folder; });
    return entries;
}

std::vector<PresetList::Entry> PresetList::allNamed(const std::string& name) const
{
    auto entries = all();
    std::erase_if(entries, [&](const Entry& entry) { return !isSameName(entry.sound->name, name); });
    return entries;
}

OwnPresetNumber PresetList::ownNumber(const OwnPresetId& id) const
{
    const auto& own = ownPresets.all();
    const auto found = std::ranges::find_if(
        own, [&](const OwnPreset& preset) { return isSamePreset(preset.id(), id) && isOneOfThese(preset); });
    return found == own.end() ? 0 : found->number;
}

std::optional<PresetList::Entry> PresetList::numbered(OwnPresetNumber number) const
{
    const auto entries = all();
    const auto found = std::ranges::find_if(
        entries, [&](const Entry& entry) { return entry.isOwn() && entry.id == SoundId{number}; });
    return found == entries.end() ? std::nullopt : std::optional{*found};
}

std::optional<SoundId> PresetList::soundNamed(const juce::String& name, const SoundFolder& folder) const
{
    if (folder.kind == SoundFolder::Kind::song) {
        const auto* found = songSounds->find(name);
        return found != nullptr ? std::optional{SoundId{found->sound}} : std::nullopt;
    }
    const auto number = ownNumber({name.toStdString(), folder.name});
    return number != 0 ? std::optional{SoundId{number}} : std::nullopt;
}

std::optional<juce::String> PresetList::problemWithName(const juce::String& name)
{
    if (name.trim().isEmpty())
        return "Type a name.";
    if (name.trim().length() > longestName)
        return "Use " + juce::String(longestName) + " letters at most.";
    return std::nullopt;
}

std::optional<juce::String> PresetList::problemWith(const OwnPresetId& id) const
{
    if (const auto problem = problemWithName(toText(id.name)))
        return problem;
    const auto isWave = isOfWaves();
    if (isWave && std::ranges::any_of(allNamed(id.name), [](const Entry& entry) { return entry.isBuiltIn(); }))
        return toText(id.name) + " is a built-in wave. Choose another name.";
    const auto isAnother = [&](const OwnPreset& own) { return !isOneOfThese(own) && isSamePreset(own.id(), id); };
    if (std::ranges::any_of(ownPresets.all(), isAnother))
        return isWave ? "A sound in your folder Waves already has this name."
                      : "One of your waves already has this name.";
    return std::nullopt;
}

std::optional<juce::String> PresetList::problemWithFolderName(const juce::String& name,
                                                              const std::optional<std::string>& old) const
{
    if (const auto problem = problemWithName(name))
        return problem;
    const auto wanted = name.trim();
    if (old && isSameName(wanted.toStdString(), shownFolderName(*old).toStdString()))
        return std::nullopt; // Only the capitals can differ.
    if (hasFolder(wanted))
        return "There is already a folder with this name.";
    if (isFolderOfWaves(wanted.toStdString()))
        return "RibBit keeps your drawn waves in a folder with this name. Choose another name.";
    if (wanted.startsWithChar('.'))
        return "A name cannot begin with a dot."; // Such folders are hidden, on the disk and in this list.
    const auto problem = iconsequence::problemWithName(wanted.toStdString());
    if (!problem)
        return std::nullopt;
    switch (*problem) {
    case NameProblem::forbiddenSign:
        return "A name cannot have \\ / : * ? \" < > |";
    case NameProblem::badEnd:
        return "A name cannot end with a dot.";
    case NameProblem::reserved:
        return "Windows keeps this name for itself.";
    default:
        return "Choose another name.";
    }
}

bool PresetList::hasFolder(const juce::String& shownName) const
{
    return std::ranges::any_of(folders(), [name = shownName.toStdString()](const SoundFolder& folder) {
        return isSameName(folder.shownName().toStdString(), name);
    });
}

juce::String PresetList::suggestFolderName() const
{
    return nextFreeName(shownFolderName({}), [this](const juce::String& name) { return hasFolder(name); });
}

juce::String PresetList::suggestName(const Entry& entry, const SoundFolder& folder) const
{
    if (folder.kind == SoundFolder::Kind::song)
        return songSounds->suggestName(entry.sound->name, entry.isBuiltIn());
    const auto isTaken = [&](const juce::String& name) { // By a wave too, because both are files.
        const OwnPresetId id{name.toStdString(), folder.name};
        return std::ranges::any_of(ownPresets.all(), [&](const OwnPreset& own) {
            return SoundId{own.number} != entry.id && isSamePreset(own.id(), id);
        });
    };
    const auto name = toText(entry.sound->name);
    const auto first = entry.isBuiltIn() ? name + " 1" : name;
    return isTaken(first) ? nextFreeName(first, isTaken) : first;
}

} // namespace iconsequence
