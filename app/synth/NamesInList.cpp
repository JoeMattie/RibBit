#include "NamesInList.h"
#include "ToText.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>

namespace iconsequence {

juce::String SoundFolder::shownName(const OwnWords& words) const
{
    if (kind == Kind::defaults)
        return name.empty() ? "Defaults" : toText(name);
    return kind == Kind::song ? thisSong : shownFolderName(name, words);
}

std::optional<juce::String> NamesInList::problemWithName(const juce::String& name)
{
    if (name.trim().isEmpty())
        return "Type a name.";
    if (name.trim().length() > longestName)
        return "Use " + juce::String(longestName) + " letters at most.";
    return std::nullopt;
}

std::optional<juce::String> NamesInList::problemWithFolderName(const juce::String& name,
                                                               const std::optional<std::string>& old) const
{
    if (const auto problem = problemWithName(name))
        return problem;
    const auto wanted = name.trim();
    if (old && isSameName(wanted.toStdString(), shownFolderName(*old, words()).toStdString()))
        return std::nullopt; // Only the capitals can differ.
    if (hasFolder(wanted))
        return "There is already a folder with this name.";
    if (const auto whyNot = whyNoFolderCalled(wanted.toStdString()))
        return whyNot;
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

bool NamesInList::hasFolder(const juce::String& name) const
{
    return std::ranges::any_of(folders(), [&](const SoundFolder& folder) {
        if (folder.kind == SoundFolder::Kind::defaults && !folder.name.empty())
            return false;
        return isSameName(shownName(folder).toStdString(), name.toStdString());
    });
}

bool NamesInList::hasOwnFolder(const std::string& name) const
{
    const auto all = folders();
    return std::ranges::find(all, SoundFolder{SoundFolder::Kind::own, name}) != all.end();
}

juce::String NamesInList::suggestFolderName() const
{
    return nextFreeName(shownFolderName({}, words()), [this](const juce::String& name) { return hasFolder(name); });
}

} // namespace iconsequence
