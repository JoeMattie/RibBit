#include "PresetList.h"
#include "ToText.h"

#include <algorithm>

namespace iconsequence {

namespace {
constexpr int mostDigitsToCountOn = 9; // The next number then fits an int, whatever the digits are.
} // namespace

PresetList::PresetList(const std::vector<Preset>& builtIn, OwnPresets& own) : builtInPresets(builtIn), ownPresets(own)
{
}

std::vector<PresetList::Entry> PresetList::all() const
{
    std::vector<Entry> entries;
    for (const auto& preset : builtInPresets)
        entries.push_back({&preset.sound, preset.purpose, false, {}, false});
    for (const auto& own : ownPresets.all())
        entries.push_back({&own.sound, "Your own sound", true, own.folder, own.report.newer});
    return entries;
}

std::vector<PresetList::Entry> PresetList::allNamed(const std::string& name) const
{
    auto entries = all();
    std::erase_if(entries, [&](const Entry& entry) { return !isSameName(entry.sound->name, name); });
    return entries;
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
    // Counts on from the number at the end, so that a copy of "Kick 2" becomes "Kick 3".
    const auto text = toText(name).trim();
    const auto withoutDigits = text.trimCharactersAtEnd("0123456789");
    const auto canCountOn = text.length() - withoutDigits.length() <= mostDigitsToCountOn;
    const auto number = canCountOn ? text.getTrailingIntValue() : 0;
    const auto stem = (number > 0 ? withoutDigits : text).trim();
    for (int next = std::max(number, 1) + 1;; ++next) {
        const auto ending = " " + juce::String(next);
        const auto candidate = (stem.substring(0, longestName - ending.length()) + ending).trim();
        if (allNamed(candidate.toStdString()).empty())
            return candidate;
    }
}

} // namespace iconsequence
