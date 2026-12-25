#include "songfile/storage/FolderNames.h"

#include "songfile/storage/FileNames.h"
#include "songfile/storage/NoteLines.h"

#include <algorithm>
#include <string_view>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

// None of these may change once a release has written them. No whole path begins like this.
constexpr std::string_view inDocuments = "{Documents}";
constexpr std::string_view inUser = "{User}";

constexpr std::string_view markName = "mark";
constexpr std::size_t longestMark = 64 * 1024;

/// The rest of the path with "/" before each name. Nothing when it is not inside.
std::optional<std::string> restInside(const fs::path& folder, const fs::path& path)
{
    const auto isSame = [](const fs::path& one, const fs::path& other) {
        return withSmallLetters(textOf(one)) == withSmallLetters(textOf(other));
    };
    const auto [end, start] = std::mismatch(folder.begin(), folder.end(), path.begin(), path.end(), isSame);
    if (end != folder.end())
        return std::nullopt;
    std::string rest;
    for (auto part = start; part != path.end(); ++part)
        rest += "/" + textOf(*part);
    return rest;
}

/// The same, but the system tells what is inside. On a Mac, /System/Volumes/Data/Users is the same folder as /Users,
/// and neither of these names leads to the other.
std::optional<std::string> restInside(Disk& disk, const fs::path& folder, fs::path path)
{
    std::string rest;
    while (!disk.isSameFile(folder, path).value_or(false)) {
        if (!path.has_relative_path())
            return std::nullopt;
        if (path.has_filename())
            rest = "/" + textOf(path.filename()) + rest;
        path = path.parent_path();
    }
    return rest;
}

/// A link or a short name can hide where a folder is, also when it is gone and only one further up is still there.
fs::path withLinksFollowed(Disk& disk, const fs::path& path)
{
    if (fs::path real = disk.resolved(path); real != path)
        return real;
    fs::path there = path;
    fs::path gone;
    while (there.has_relative_path() && disk.look(there) != Found::folder) {
        gone = gone.empty() ? there.filename() : there.filename() / gone;
        there = there.parent_path();
    }
    return gone.empty() ? disk.resolved(there) : disk.resolved(there) / gone;
}

/// The same after such a word. Nothing for any other name.
std::optional<std::string> restAfter(std::string_view word, std::string_view name)
{
    if (!name.starts_with(word) || (name.size() > word.size() && name[word.size()] != '/'))
        return std::nullopt;
    return std::string(name.substr(std::min(word.size() + 1, name.size())));
}

/// The first one in the file. Another copy of the app can have added one at the same moment.
DiskResult readMark(Disk& disk, const fs::path& file, std::string& mark)
{
    std::string text;
    const DiskResult read = disk.read(file, longestMark, text);
    for (const auto& line : linesOfNote(text))
        for (const auto& [name, value] : line)
            if (name == markName && mark.empty())
                mark = value;
    return read;
}

} // namespace

FolderNames::FolderNames(Disk& usedDisk, UserFolders folders)
    : disk(usedDisk), file(std::move(folders.places) / "account")
{
    if (!folders.documents.empty())
        words.push_back({inDocuments, std::move(folders.documents)});
    if (!folders.user.empty())
        words.push_back({inUser, std::move(folders.user)});
    markRead = readMark(disk, file, mark);
    if (!mark.empty() || markRead == DiskResult::missing || isFileDeleted(disk, file))
        markRead = DiskResult::done;
}

DiskResult FolderNames::makeMark()
{
    if (!mark.empty())
        return DiskResult::done;
    static_cast<void>(disk.makeFolder(file.parent_path())); // If that fails, writing fails too.
    const std::string line = NoteLine().add(markName, randomLetters() + randomLetters()).finish();
    if (const DiskResult added = addToNote(disk, file, line); added != DiskResult::done)
        return added;
    const DiskResult read = readMark(disk, file, mark);
    return read == DiskResult::done && mark.empty() ? DiskResult::failed : read;
}

NotedFolder FolderNames::nameOf(const fs::path& folder) const
{
    const fs::path real = withLinksFollowed(disk, folder);
    for (const auto& [word, stands] : words) {
        auto rest = restInside(stands, folder);
        if (!rest)
            rest = restInside(withLinksFollowed(disk, stands), real);
        if (!rest)
            rest = restInside(disk, stands, real);
        if (!rest) // A link in there leads out, and the user folder has another name in this path.
            rest = restInside(disk, stands, folder);
        if (rest)
            return {std::string(word) + *rest, mark};
    }
    return {textOf(folder), {}};
}

std::optional<fs::path> FolderNames::find(const NotedFolder& noted) const
{
    if (!noted.name.starts_with('{'))
        return pathOf(noted.name);
    if (mark.empty() || noted.account != mark)
        return std::nullopt;
    for (const auto& [word, stands] : words)
        if (const auto rest = restAfter(word, noted.name))
            return rest->empty() ? stands : stands / pathOf(*rest);
    return std::nullopt;
}

} // namespace iconsequence
