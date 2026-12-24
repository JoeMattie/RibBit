#include "PresetList.h"
#include "ToText.h"

#include <algorithm>

namespace iconsequence {

PresetList::PresetList(const std::vector<Preset>& builtIn, OwnPresets& own) : builtInPresets(builtIn), ownPresets(own)
{
}

std::vector<PresetList::Entry> PresetList::all() const
{
    std::vector<Entry> entries;
    for (const auto& preset : builtInPresets)
        entries.push_back({&preset.sound, preset.purpose, false});
    for (const auto& sound : ownPresets.all())
        entries.push_back({&sound, "Your own sound", true});
    return entries;
}

std::optional<PresetList::Entry> PresetList::find(const std::string& name) const
{
    const auto entries = all();
    const auto found =
        std::ranges::find_if(entries, [&](const Entry& entry) { return isSameName(entry.sound->name, name); });
    return found == entries.end() ? std::nullopt : std::optional(*found);
}

std::optional<juce::String> PresetList::problemWithName(const juce::String& name) const
{
    if (name.trim().isEmpty())
        return "Type a name.";
    if (name.trim().length() > longestName)
        return "Use " + juce::String(longestName) + " letters at most.";
    const auto existing = find(name.trim().toStdString());
    if (existing && !existing->isOwn)
        return name.trim() + " is a built-in sound. Choose another name.";
    return std::nullopt;
}

juce::String PresetList::suggestName(const std::string& name) const
{
    // Counts on from the number at the end, so that a copy of "Kick 2" becomes "Kick 3".
    const auto text = toText(name).trim();
    const auto number = text.getTrailingIntValue();
    const auto stem = (number > 0 ? text.trimCharactersAtEnd("0123456789") : text).trim();
    for (int next = std::max(number, 1) + 1;; ++next) {
        const auto ending = " " + juce::String(next);
        const auto candidate = stem.substring(0, longestName - ending.length()) + ending;
        if (!find(candidate.toStdString()))
            return candidate;
    }
}

} // namespace iconsequence
