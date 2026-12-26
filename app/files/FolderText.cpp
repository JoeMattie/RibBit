#include "FolderText.h"

namespace iconsequence {

namespace {
const juce::String leftOutSign = juce::String::fromUTF8("…");

struct Name {
    juce::String text;
    bool isKept = false;
    int differsFrom = 0; // The first letter by which it differs from the most similar name in its place.
};

juce::StringArray namesIn(const juce::String& path)
{
    auto names = juce::StringArray::fromTokens(path, juce::File::getSeparatorString(), {});
    names.removeEmptyStrings();
    return names;
}

int lettersInCommon(const juce::String& one, const juce::String& other)
{
    int count = 0;
    while (count < juce::jmin(one.length(), other.length()) && one[count] == other[count])
        ++count;
    return count;
}

// Compared from the end, because the folder's own name is there.
void keepWhatDiffers(std::vector<Name>& names, const juce::StringArray& other)
{
    auto name = static_cast<int>(names.size()) - 1;
    auto place = other.size() - 1;
    while (name > 0 && place >= 0 && names[static_cast<size_t>(name)].text == other[place]) {
        --name;
        --place;
    }
    auto& differs = names[static_cast<size_t>(name)];
    differs.isKept = true;
    if (place >= 0 && differs.text != other[place])
        differs.differsFrom = juce::jmax(differs.differsFrom, lettersInCommon(differs.text, other[place]));
}

juce::String shortened(const Name& name, int letters)
{
    const auto& text = name.text;
    if (text.length() <= letters)
        return text;
    if (name.differsFrom < letters - 1)
        return text.substring(0, letters - 1).trimEnd() + leftOutSign;
    const auto atStart = letters / 3;
    const auto atEnd = letters - atStart - 1;
    const auto from = juce::jmin(name.differsFrom, text.length() - atEnd);
    const auto rest = text.substring(from);
    return text.substring(0, atStart) + leftOutSign +
           (rest.length() > atEnd ? rest.substring(0, atEnd - 1) + leftOutSign : rest);
}

juce::String joined(const std::vector<Name>& names, const juce::String& beforeFirst, size_t keptAtEnd, int letters)
{
    juce::StringArray parts;
    for (size_t name = 0; name < names.size(); ++name) {
        if (names[name].isKept || name + keptAtEnd >= names.size())
            parts.add((name == 0 ? beforeFirst : juce::String{}) + shortened(names[name], letters));
        else if (parts.isEmpty() || parts[parts.size() - 1] != leftOutSign)
            parts.add(leftOutSign);
    }
    return parts.joinIntoString(juce::File::getSeparatorString());
}
} // namespace

juce::String folderText(const juce::File& folder, const juce::File& home)
{
    if (folder == home)
        return folder.getFileName();
    return folder.isAChildOf(home) ? folder.getRelativePathFrom(home) : folder.getFullPathName();
}

juce::String shortFolderText(const juce::String& text, const juce::StringArray& others,
                             const std::function<bool(const juce::String&)>& fits)
{
    std::vector<Name> names;
    for (const auto& name : namesIn(text))
        names.push_back({name});
    if (names.empty() || fits(text))
        return text;
    for (const auto& other : others)
        if (other != text)
            keepWhatDiffers(names, namesIn(other));

    // Such as the \\ of a server.
    const auto beforeFirst = text.upToFirstOccurrenceOf(names.front().text, false, false);
    const auto longest = std::ranges::max(names, {}, [](const Name& name) { return name.text.length(); }).text.length();
    auto shorter = text;
    for (auto keptAtEnd = names.size() - 1; keptAtEnd > 0; --keptAtEnd)
        if (shorter = joined(names, beforeFirst, keptAtEnd, longest); fits(shorter))
            return shorter;
    constexpr int fewestLetters = 6;
    for (auto letters = longest - 1; letters >= fewestLetters && !fits(shorter); --letters)
        shorter = joined(names, beforeFirst, 1, letters);
    return shorter;
}

} // namespace iconsequence
