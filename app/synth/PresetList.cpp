#include "PresetList.h"
#include "ToText.h"

#include <algorithm>

namespace iconsequence {

juce::String SoundFolder::shownName() const
{
    return kind == Kind::defaults ? "Defaults" : shownFolderName(name);
}

PresetList::PresetList(const std::vector<Preset>& builtIn, OwnPresets& own) : builtInPresets(builtIn), ownPresets(own)
{
}

std::vector<PresetList::Entry> PresetList::all() const
{
    std::vector<Entry> entries;
    for (const auto& preset : builtInPresets)
        entries.push_back({&preset.sound, preset.purpose, false, {}, false});
    for (const auto& folder : ownPresets.folders())
        for (const auto& own : ownPresets.all())
            if (own.folder == folder)
                entries.push_back({&own.sound, "Your own sound", true, own.folder, own.report.newer, own.number});
    return entries;
}

std::vector<SoundFolder> PresetList::folders() const
{
    std::vector<SoundFolder> all{SoundFolder{}};
    for (auto& name : ownPresets.folders())
        all.push_back({SoundFolder::Kind::own, std::move(name)});
    return all;
}

std::vector<PresetList::Entry> PresetList::soundsIn(const SoundFolder& folder) const
{
    auto entries = all();
    std::erase_if(entries, [&](const Entry& entry) { return entry.place() != folder; });
    return entries;
}

std::vector<PresetList::Entry> PresetList::allNamed(const std::string& name) const
{
    auto entries = all();
    std::erase_if(entries, [&](const Entry& entry) { return !isSameName(entry.sound->name, name); });
    return entries;
}

std::vector<OwnPresetNumber> PresetList::ownNamed(const std::string& name) const
{
    std::vector<OwnPresetNumber> numbers;
    for (const auto& entry : allNamed(name))
        if (entry.isOwn)
            numbers.push_back(entry.number);
    return numbers;
}

std::optional<juce::String> PresetList::problemWithName(const juce::String& name) const
{
    if (name.trim().isEmpty())
        return "Type a name.";
    if (name.trim().length() > longestName)
        return "Use " + juce::String(longestName) + " letters at most.";
    if (std::ranges::any_of(allNamed(name.trim().toStdString()), [](const Entry& entry) { return !entry.isOwn; }))
        return name.trim() + " is a built-in sound. Choose another name.";
    return std::nullopt;
}

juce::String PresetList::suggestName(const std::string& name) const
{
    return nextFreeName(toText(name),
                        [this](const juce::String& other) { return !allNamed(other.toStdString()).empty(); });
}

} // namespace iconsequence
