#include "PresetList.h"
#include "ToText.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>

namespace iconsequence {

juce::String SoundFolder::shownName() const
{
    return kind == Kind::song ? thisSong : (kind == Kind::defaults ? "Defaults" : shownFolderName(name));
}

PresetList::PresetList(const std::vector<Preset>& builtIn, OwnPresets& own, AppContext& context)
    : builtInPresets(builtIn), ownPresets(own), songSounds(context)
{
}

std::vector<PresetList::Entry> PresetList::all() const
{
    std::vector<Entry> entries;
    for (const auto& saved : songSounds.all())
        entries.push_back({&saved, "Saved in this song", {SoundFolder::Kind::song}, saved.sound});
    for (const auto& preset : builtInPresets)
        entries.push_back({&preset.sound, preset.purpose, {}});
    for (const auto& folder : ownPresets.folders())
        for (const auto& own : ownPresets.all())
            if (own.folder == folder)
                entries.push_back({&own.sound, "Your own sound", {SoundFolder::Kind::own, own.folder}, own.number});
    return entries;
}

std::vector<SoundFolder> PresetList::folders() const
{
    std::vector<SoundFolder> all{{SoundFolder::Kind::song}, {SoundFolder::Kind::defaults}};
    for (auto& name : ownPresets.folders())
        all.push_back({SoundFolder::Kind::own, std::move(name)});
    return all;
}

bool PresetList::hasOwnFolder(const std::string& name) const
{
    const auto own = ownPresets.folders();
    return std::ranges::find(own, name) != own.end();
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
    const auto found =
        std::ranges::find_if(own, [&](const OwnPreset& preset) { return isSamePreset(preset.id(), id); });
    return found == own.end() ? 0 : found->number;
}

std::optional<SoundId> PresetList::soundNamed(const juce::String& name, const SoundFolder& folder) const
{
    if (folder.kind == SoundFolder::Kind::song) {
        const auto* found = songSounds.find(name);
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

std::optional<juce::String> PresetList::problemWithFolderName(const juce::String& name) const
{
    if (const auto problem = problemWithName(name))
        return problem;
    const auto wanted = name.trim();
    if (hasFolder(wanted))
        return "There is already a folder with this name.";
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
        return songSounds.suggestName(entry.sound->name, entry.isBuiltIn());
    const auto isTaken = [&](const juce::String& name) {
        const auto other = soundNamed(name, folder);
        return other && other != entry.id;
    };
    const auto name = toText(entry.sound->name);
    const auto first = entry.isBuiltIn() ? name + " 1" : name;
    return isTaken(first) ? nextFreeName(first, isTaken) : first;
}

} // namespace iconsequence
