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
    return std::ranges::find_if(presets, [&](const auto& preset) { return isSamePreset(preset.id(), id); });
}

template <typename Content>
bool isOwnWave(const OwnPresetOf<Content>& preset)
{
    if constexpr (canBeWave<Content>)
        return ownWaveIn(preset) != nullptr;
    else
        return false;
}

Error nameIsTaken(const OwnWords& words)
{
    return {ErrorKind::refused, std::string{"This folder already has a "} + words.noun + " with this name."};
}

Error noSuchFolder()
{
    return {ErrorKind::refused, "That folder is not there any more."};
}

Error noSuchSound(const OwnWords& words)
{
    return {ErrorKind::refused, std::string{"That "} + words.noun + " is not there any more."};
}

} // namespace

juce::String shownFolderName(const std::string& folder, const OwnWords& words)
{
    if (folder.empty())
        return words.mainFolder;
    return isSameName(folder, words.folderOfSong) ? toText(folder) + " (yours)" : toText(folder);
}

juce::String nameWithFolder(const juce::String& name, const juce::String& shownFolder)
{
    return juce::String::fromUTF8("“") + name + juce::String::fromUTF8("” in ") + shownFolder;
}

std::string folderNamed(const std::string& shownName, const OwnWords& words)
{
    return isSameName(shownName, words.mainFolder) ? std::string{} : shownName;
}

juce::String nameWithFolder(const OwnPresetId& id, const OwnWords& words)
{
    return nameWithFolder(toText(id.name), shownFolderName(id.folder, words));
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

template <typename Content>
std::vector<std::string> OwnPresetsInMemoryOf<Content>::folders() const
{
    return folderNames;
}

template <typename Content>
Status OwnPresetsInMemoryOf<Content>::makeFolder(const std::string& name)
{
    putFolder(folderNamed(name, ownWords<Content>));
    return Done{};
}

template <typename Content>
std::string OwnPresetsInMemoryOf<Content>::putFolder(const std::string& name)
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

template <typename Content>
void OwnPresetsInMemoryOf<Content>::removeFolderIfEmpty(const std::string& name)
{
    if (std::ranges::find(presets, name, &OwnPreset::folder) == presets.end())
        std::erase(folderNames, std::string{name}); // The name can be one of these.
    keepOneForSounds();
}

template <typename Content>
void OwnPresetsInMemoryOf<Content>::keepOneForSounds()
{
    const auto isForWaves = [](const std::string& name) { return canBeWave<Content> && isFolderOfWaves(name); };
    if (std::ranges::all_of(folderNames, isForWaves))
        putFolder({});
}

template <typename Content>
std::vector<OwnPresetId> OwnPresetsInMemoryOf<Content>::soundsIn(const std::string& folder) const
{
    std::vector<OwnPresetId> found;
    for (const auto& preset : presets)
        if (isSameName(preset.folder, folder) && !isOwnWave(preset))
            found.push_back(preset.id());
    return found;
}

template <typename Content>
Status OwnPresetsInMemoryOf<Content>::renameFolder(const std::string& folder, const std::string& newName)
{
    const auto placeOfFolder = [this](const std::string& name) {
        return std::ranges::find_if(folderNames, [&](const auto& other) { return isSameName(other, name); });
    };
    const auto found = placeOfFolder(folder);
    if (found == folderNames.end())
        return noSuchFolder();
    const auto old = *found;
    const auto wanted = folderNamed(newName, ownWords<Content>);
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

template <typename Content>
Status OwnPresetsInMemoryOf<Content>::removeFolder(const std::string& folder)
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

template <typename Content>
Status OwnPresetsInMemoryOf<Content>::save(OwnPreset preset)
{
    if (find(preset.id()) != nullptr)
        return nameIsTaken(ownWords<Content>);
    preset.number = newNumber();
    put(std::move(preset));
    return Done{};
}

template <typename Content>
Status OwnPresetsInMemoryOf<Content>::replace(OwnPresetNumber number, OwnPreset preset)
{
    if (find(number) == nullptr)
        return noSuchSound(ownWords<Content>);
    if (const auto* other = find(preset.id()); other != nullptr && other->number != number)
        return nameIsTaken(ownWords<Content>);
    preset.number = number;
    put(std::move(preset));
    return Done{};
}

template <typename Content>
void OwnPresetsInMemoryOf<Content>::saveOver(OwnPresetNumber number, OwnPreset preset,
                                             std::function<void(const SavedOver&)> then)
{
    const auto saved = replace(number, std::move(preset));
    then(saved ? SavedOver{SavedOver::End::saved} : SavedOver{SavedOver::End::refused, saved.error().message});
}

template <typename Content>
void OwnPresetsInMemoryOf<Content>::whenSaved(OwnPresetNumber number, std::function<void(const OwnPresetId&)> then)
{
    if (const auto* preset = find(number))
        then(preset->id());
}

template <typename Content>
Status OwnPresetsInMemoryOf<Content>::rename(const OwnPresetId& id, const std::string& newName)
{
    const auto found = placeOf(presets, id);
    if (found == presets.end())
        return noSuchSound(ownWords<Content>);
    if (const auto* other = find(OwnPresetId{newName, id.folder}); other != nullptr && other->number != found->number)
        return Error{ErrorKind::refused, canBeWave<Content> ? "You already have a sound or a wave with this name."
                                                            : "You already have a preset with this name."};
    found->sound.name = newName;
    sortByName();
    return Done{};
}

template <typename Content>
Status OwnPresetsInMemoryOf<Content>::remove(const OwnPresetId& id)
{
    const auto found = placeOf(presets, id);
    if (found == presets.end())
        return noSuchSound(ownWords<Content>);
    presets.erase(found);
    return Done{};
}

template <typename Content>
Status OwnPresetsInMemoryOf<Content>::move(OwnPresetNumber number, const OwnPresetId& to)
{
    const auto* found = find(number);
    if (found == nullptr)
        return noSuchSound(ownWords<Content>);
    auto moved = *found;
    moved.folder = to.folder;
    moved.sound.name = to.name;
    if (const auto* other = find(moved.id()); other != nullptr && other->number != number)
        return nameIsTaken(ownWords<Content>);
    put(std::move(moved));
    return Done{};
}

template <typename Content>
const OwnPresetOf<Content>* OwnPresetsInMemoryOf<Content>::find(OwnPresetNumber number) const
{
    const auto found = std::ranges::find(presets, number, &OwnPreset::number);
    return found == presets.end() ? nullptr : &*found;
}

template <typename Content>
const OwnPresetOf<Content>* OwnPresetsInMemoryOf<Content>::find(const OwnPresetId& id) const
{
    const auto found = placeOf(presets, id);
    return found == presets.end() ? nullptr : &*found;
}

template <typename Content>
void OwnPresetsInMemoryOf<Content>::put(OwnPreset preset)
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

template <typename Content>
void OwnPresetsInMemoryOf<Content>::sortByName()
{
    std::ranges::stable_sort(presets, [](const OwnPreset& a, const OwnPreset& b) {
        return toText(a.sound.name).compareNatural(toText(b.sound.name)) < 0;
    });
}

template class OwnPresetsInMemoryOf<Instrument>;
template class OwnPresetsInMemoryOf<NamedEffect>;

} // namespace iconsequence
