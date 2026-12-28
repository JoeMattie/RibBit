#include "OwnPresets.h"
#include "OwnWaves.h"
#include "ToText.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {

constexpr int mostDigitsToCountOn = 9; // The next number then fits an int, whatever the digits are.

auto placeOf(auto& presets, const OwnPresetId& id)
{
    return std::ranges::find_if(presets, [&](const OwnPreset& preset) { return isSamePreset(preset.id(), id); });
}

Error nameIsTaken()
{
    return {ErrorKind::refused, "This folder already has a sound with this name."};
}

Error noSuchFolder()
{
    return {ErrorKind::refused, "That folder is not there any more."};
}

Error noSuchSound()
{
    return {ErrorKind::refused, "That sound is not there any more."};
}

} // namespace

juce::String shownFolderName(const std::string& folder)
{
    if (folder.empty())
        return "Custom 1";
    return isSameName(folder, thisSong) ? toText(folder) + " (yours)" : toText(folder);
}

juce::String nameWithFolder(const juce::String& name, const juce::String& shownFolder)
{
    return juce::String::fromUTF8("“") + name + juce::String::fromUTF8("” in ") + shownFolder;
}

std::string folderNamed(const std::string& shownName)
{
    return isSameName(shownName, shownFolderName({}).toStdString()) ? std::string{} : shownName;
}

juce::String nameWithFolder(const OwnPresetId& id)
{
    return nameWithFolder(toText(id.name), shownFolderName(id.folder));
}

bool isSameName(const std::string& a, const std::string& b)
{
    return isSameFileName(a, b);
}

bool isSamePreset(const OwnPresetId& a, const OwnPresetId& b)
{
    return isSameName(a.name, b.name) && isSameName(a.folder, b.folder);
}

juce::String nextFreeName(const juce::String& name, const std::function<bool(const juce::String&)>& isTaken)
{
    const auto text = name.trim();
    const auto withoutDigits = text.trimCharactersAtEnd("0123456789");
    const auto canCountOn = text.length() - withoutDigits.length() <= mostDigitsToCountOn;
    const auto number = canCountOn ? text.getTrailingIntValue() : 0;
    const auto stem = (number > 0 ? withoutDigits : text).trim();
    for (int next = std::max(number, 1) + 1;; ++next) {
        const auto ending = " " + juce::String(next);
        const auto candidate = (stem.substring(0, longestInstrumentName - ending.length()) + ending).trim();
        if (!isTaken(candidate))
            return candidate;
    }
}

std::vector<std::string> OwnPresetsInMemory::folders() const
{
    return folderNames;
}

Status OwnPresetsInMemory::makeFolder(const std::string& name)
{
    putFolder(folderNamed(name));
    return Done{};
}

std::string OwnPresetsInMemory::putFolder(const std::string& name)
{
    const auto found = std::ranges::find_if(folderNames, [&](const auto& other) { return isSameName(other, name); });
    if (found != folderNames.end())
        return *found;
    folderNames.push_back(name);
    std::ranges::stable_sort(folderNames, [](const std::string& a, const std::string& b) {
        return toText(a).compareNatural(toText(b)) < 0;
    });
    return name;
}

void OwnPresetsInMemory::removeFolderIfEmpty(const std::string& name)
{
    if (std::ranges::find(presets, name, &OwnPreset::folder) == presets.end())
        std::erase(folderNames, std::string{name}); // The name can be one of these.
    keepOneForSounds();
}

void OwnPresetsInMemory::keepOneForSounds()
{
    if (std::ranges::all_of(folderNames, isFolderOfWaves))
        putFolder({});
}

std::vector<OwnPresetId> OwnPresetsInMemory::soundsIn(const std::string& folder) const
{
    std::vector<OwnPresetId> found;
    for (const auto& preset : presets)
        if (isSameName(preset.folder, folder) && ownWaveIn(preset) == nullptr)
            found.push_back(preset.id());
    return found;
}

Status OwnPresetsInMemory::renameFolder(const std::string& folder, const std::string& newName)
{
    const auto placeOfFolder = [this](const std::string& name) {
        return std::ranges::find_if(folderNames, [&](const auto& other) { return isSameName(other, name); });
    };
    const auto found = placeOfFolder(folder);
    if (found == folderNames.end())
        return noSuchFolder();
    const auto old = *found;
    const auto wanted = folderNamed(newName);
    if (!isSameName(old, wanted) && placeOfFolder(wanted) != folderNames.end())
        return Error{ErrorKind::refused, "There is already a folder with this name."};
    const auto sounds = soundsIn(old);
    folderNames.erase(found);
    const auto now = putFolder(wanted);
    for (const auto& id : sounds)
        placeOf(presets, id)->folder = now;
    if (std::ranges::find(presets, old, &OwnPreset::folder) != presets.end())
        putFolder(old);
    return Done{};
}

Status OwnPresetsInMemory::removeFolder(const std::string& folder)
{
    const auto found = std::ranges::find_if(folderNames, [&](const auto& name) { return isSameName(name, folder); });
    if (found == folderNames.end())
        return noSuchFolder();
    const auto old = *found;
    for (const auto& id : soundsIn(old))
        presets.erase(placeOf(presets, id));
    removeFolderIfEmpty(old);
    return Done{};
}

Status OwnPresetsInMemory::save(OwnPreset preset)
{
    if (find(preset.id()) != nullptr)
        return nameIsTaken();
    preset.number = newNumber();
    put(std::move(preset));
    return Done{};
}

Status OwnPresetsInMemory::replace(OwnPresetNumber number, OwnPreset preset)
{
    if (find(number) == nullptr)
        return noSuchSound();
    if (const auto* other = find(preset.id()); other != nullptr && other->number != number)
        return nameIsTaken();
    preset.number = number;
    put(std::move(preset));
    return Done{};
}

void OwnPresetsInMemory::saveOver(OwnPresetNumber number, OwnPreset preset, std::function<void(const SavedOver&)> then)
{
    const auto saved = replace(number, std::move(preset));
    then(saved ? SavedOver{SavedOver::End::saved} : SavedOver{SavedOver::End::refused, saved.error().message});
}

void OwnPresetsInMemory::whenSaved(OwnPresetNumber number, std::function<void(const OwnPresetId&)> then)
{
    if (const auto* preset = find(number))
        then(preset->id());
}

Status OwnPresetsInMemory::rename(const OwnPresetId& id, const std::string& newName)
{
    const auto found = placeOf(presets, id);
    if (found == presets.end())
        return noSuchSound();
    if (const auto* other = find(OwnPresetId{newName, id.folder}); other != nullptr && other->number != found->number)
        return Error{ErrorKind::refused, "You already have a sound or a wave with this name."};
    found->sound.name = newName;
    sortByName();
    return Done{};
}

Status OwnPresetsInMemory::remove(const OwnPresetId& id)
{
    const auto found = placeOf(presets, id);
    if (found == presets.end())
        return noSuchSound();
    presets.erase(found);
    return Done{};
}

Status OwnPresetsInMemory::move(OwnPresetNumber number, const OwnPresetId& to)
{
    const auto* found = find(number);
    if (found == nullptr)
        return noSuchSound();
    auto moved = *found;
    moved.folder = to.folder;
    moved.sound.name = to.name;
    if (const auto* other = find(moved.id()); other != nullptr && other->number != number)
        return nameIsTaken();
    put(std::move(moved));
    return Done{};
}

const OwnPreset* OwnPresetsInMemory::find(OwnPresetNumber number) const
{
    const auto found = std::ranges::find(presets, number, &OwnPreset::number);
    return found == presets.end() ? nullptr : &*found;
}

const OwnPreset* OwnPresetsInMemory::find(const OwnPresetId& id) const
{
    const auto found = placeOf(presets, id);
    return found == presets.end() ? nullptr : &*found;
}

void OwnPresetsInMemory::put(OwnPreset preset)
{
    preset.folder = putFolder(preset.folder);
    if (const auto other = placeOf(presets, preset.id()); other != presets.end() && other->number != preset.number)
        other->sound.name = nextFreeName(toText(other->sound.name), [&](const juce::String& name) {
                                return find(OwnPresetId{name.toStdString(), preset.folder}) != nullptr;
                            }).toStdString();
    newestNumber = std::max(newestNumber, preset.number);
    if (const auto older = std::ranges::find(presets, preset.number, &OwnPreset::number); older != presets.end())
        *older = std::move(preset);
    else
        presets.push_back(std::move(preset));
    sortByName();
}

void OwnPresetsInMemory::sortByName()
{
    std::ranges::stable_sort(presets, [](const OwnPreset& a, const OwnPreset& b) {
        return toText(a.sound.name).compareNatural(toText(b.sound.name)) < 0;
    });
}

} // namespace iconsequence
