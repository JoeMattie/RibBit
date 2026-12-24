#include "OwnPresets.h"
#include "ToText.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {

auto findByName(std::vector<Instrument>& sounds, const std::string& name)
{
    return std::ranges::find_if(sounds, [&](const Instrument& sound) { return isSameName(sound.name, name); });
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

Status OwnPresetsInMemory::save(Instrument sound)
{
    if (const auto older = findByName(sounds, sound.name); older != sounds.end())
        *older = std::move(sound);
    else
        sounds.push_back(std::move(sound));
    sortByName();
    return Done{};
}

Status OwnPresetsInMemory::rename(const std::string& name, const std::string& newName)
{
    const auto found = findByName(sounds, name);
    if (found == sounds.end())
        return noSuchSound();
    found->name = newName;
    sortByName();
    return Done{};
}

Status OwnPresetsInMemory::remove(const std::string& name)
{
    const auto found = findByName(sounds, name);
    if (found == sounds.end())
        return noSuchSound();
    sounds.erase(found);
    return Done{};
}

void OwnPresetsInMemory::sortByName()
{
    std::ranges::sort(sounds, [](const Instrument& a, const Instrument& b) {
        return toText(a.name).compareNatural(toText(b.name)) < 0;
    });
}

} // namespace iconsequence
