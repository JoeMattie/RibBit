#include "PresetList.h"
#include "ToText.h"

#include <algorithm>

namespace iconsequence {

PresetList::PresetList(const std::vector<Preset>& builtIn, OwnPresets& own) : builtInPresets(builtIn), ownPresets(own)
{
}

PresetList::PresetList(std::span<const FactoryFolder> factory, OwnPresets& own, AppContext& context)
    : families(factory), ownPresets(own), songSounds(context)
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
    for (const auto& family : families)
        for (const auto& preset : family.presets)
            entries.push_back({&preset.sound, preset.purpose, {SoundFolder::Kind::defaults, family.name}});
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
    if (!hasFactoryFolders())
        all.push_back({SoundFolder::Kind::defaults});
    for (const auto& family : families)
        all.push_back({SoundFolder::Kind::defaults, family.name});
    for (auto& name : ownPresets.folders())
        if (!isFolderOfWaves(name) || hasSound(name))
            all.push_back({SoundFolder::Kind::own, std::move(name)});
    return all;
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
    if (folder.kind == SoundFolder::Kind::defaults)
        return std::nullopt;
    const auto number = ownNumber({name.toStdString(), folder.name});
    return number != 0 ? std::optional{SoundId{number}} : std::nullopt;
}

std::optional<juce::String> PresetList::problemWithNameIn(const SoundFolder& folder, const juce::String& name) const
{
    return folder.kind == SoundFolder::Kind::song ? problemWithName(name)
                                                  : problemWith({name.toStdString(), folder.name});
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

std::optional<juce::String> PresetList::whyNoFolderCalled(const std::string& name) const
{
    if (!isFolderOfWaves(name))
        return std::nullopt;
    return "RibBit keeps your drawn waves in a folder with this name. Choose another name.";
}

juce::String PresetList::suggestName(const Entry& entry, const SoundFolder& folder) const
{
    if (folder.kind == SoundFolder::Kind::song)
        return songSounds->suggestName(entry.sound->name, entry.isBuiltIn());
    const auto isTaken = [&](const juce::String& name) { // By a wave too, because both are files.
        const OwnPresetId id{name.toStdString(), folder.name};
        return std::ranges::any_of(ownPresets.all(), [&](const OwnPreset& own) { return isSamePreset(own.id(), id); });
    };
    const auto name = toText(entry.sound->name);
    const auto first = entry.isBuiltIn() ? name + " 1" : name;
    return isTaken(first) ? nextFreeName(first, isTaken) : first;
}

} // namespace iconsequence
