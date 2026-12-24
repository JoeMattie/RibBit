#include "OwnPresets.h"
#include "ToText.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {

auto find(std::vector<OwnPreset>& presets, const OwnPresetId& id)
{
    return std::ranges::find_if(presets, [&](const OwnPreset& preset) { return isSamePreset(preset.id(), id); });
}

Error noSuchSound()
{
    return {ErrorKind::refused, "That sound is not there any more."};
}

} // namespace

bool isSameName(const std::string& a, const std::string& b)
{
    return toText(a).equalsIgnoreCase(toText(b));
}

bool isSamePreset(const OwnPresetId& a, const OwnPresetId& b)
{
    return a.folder == b.folder && isSameName(a.name, b.name);
}

Status OwnPresetsInMemory::save(OwnPreset preset)
{
    if (const auto older = find(presets, preset.id()); older != presets.end())
        *older = std::move(preset);
    else
        presets.push_back(std::move(preset));
    sortByName();
    return Done{};
}

Status OwnPresetsInMemory::rename(const OwnPresetId& id, const std::string& newName)
{
    const auto found = find(presets, id);
    if (found == presets.end())
        return noSuchSound();
    found->sound.name = newName;
    sortByName();
    return Done{};
}

Status OwnPresetsInMemory::remove(const OwnPresetId& id)
{
    const auto found = find(presets, id);
    if (found == presets.end())
        return noSuchSound();
    presets.erase(found);
    return Done{};
}

void OwnPresetsInMemory::sortByName()
{
    std::ranges::stable_sort(presets, [](const OwnPreset& a, const OwnPreset& b) {
        return toText(a.sound.name).compareNatural(toText(b.sound.name)) < 0;
    });
}

} // namespace iconsequence
