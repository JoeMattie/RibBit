#include "songfile/storage/FolderNames.h"

#include "songfile/storage/FileNames.h"
#include "songfile/storage/KeyedHash.h"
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
constexpr std::string_view keyName = "key";
constexpr std::size_t longestMark = 64 * 1024;

/// Windows takes / as well as its own separator. A folder must have the same name in the note either way.
fs::path withOneSeparator(fs::path path)
{
    return path.make_preferred();
}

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
    if (const fs::path real = disk.resolved(path); real != path)
        return withOneSeparator(real);
    fs::path there = path;
    fs::path gone;
    while (there.has_relative_path() && disk.look(there) != Found::folder) {
        gone = gone.empty() ? there.filename() : there.filename() / gone;
        there = there.parent_path();
    }
    return withOneSeparator(gone.empty() ? disk.resolved(there) : disk.resolved(there) / gone);
}

/// The same after such a word. Nothing for any other name.
std::optional<std::string> restAfter(std::string_view word, std::string_view name)
{
    if (!name.starts_with(word) || (name.size() > word.size() && name[word.size()] != '/'))
        return std::nullopt;
    return std::string(name.substr(std::min(word.size() + 1, name.size())));
}

/// The first ones in the file. Another copy of the app can have added some at the same moment.
DiskResult readMark(Disk& disk, const fs::path& file, std::string& mark, std::string& key)
{
    std::string text;
    const DiskResult read = disk.read(file, longestMark, text);
    for (const auto& line : linesOfNote(text))
        for (const auto& [name, value] : line)
            if (std::string* const wanted = name == markName ? &mark : name == keyName ? &key : nullptr;
                wanted && wanted->empty())
                *wanted = value;
    return read;
}

bool isFingerprint(std::string_view name)
{
    return name.size() == 18 && name.front() == '{' && name.back() == '}' &&
           name.substr(1, 16).find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

bool hasFingerprint(const fs::path& path)
{
    return std::ranges::any_of(path, [](const fs::path& part) { return isFingerprint(textOf(part)); });
}

/// The folder may not be there, so the system cannot tell where ".." leads.
bool goesBack(const fs::path& path)
{
    return std::ranges::any_of(path, [](const fs::path& part) { return part == fs::path(".."); });
}

} // namespace

ReadablePath readablePartOf(const fs::path& path)
{
    ReadablePath readable;
    for (const fs::path& part : path) {
        const std::string name = textOf(part);
        const bool isFirst = part == *path.begin();
        if (isFirst && (name == inDocuments || name == inUser)) {
            readable.isOfOtherAccount = true;
            if (name == inDocuments)
                readable.folder = pathOf(name.substr(1, name.size() - 2));
        } else if (isFingerprint(name)) {
            readable.isCut = true;
            return readable;
        } else {
            readable.folder /= part;
        }
    }
    return readable;
}

FolderNames::FolderNames(Disk& usedDisk, UserFolders folders)
    : disk(usedDisk), file(std::move(folders.places) / "account"), user(withOneSeparator(folders.user))
{
    if (!folders.documents.empty())
        words.push_back({inDocuments, withOneSeparator(std::move(folders.documents))});
    if (!user.empty())
        words.push_back({inUser, user});
    markRead = readMark(disk, file, mark, key);
    if (!mark.empty() || markRead == DiskResult::missing || isFileDeleted(disk, file))
        markRead = DiskResult::done;
}

DiskResult FolderNames::makeMark()
{
    const auto isWhole = [&] { return !mark.empty() && !key.empty(); };
    if (isWhole())
        return DiskResult::done;
    static_cast<void>(disk.makeFolder(file.parent_path())); // If that fails, writing fails too.
    NoteLine line; // The file can be damaged. What is left of it still counts.
    if (mark.empty())
        line.add(markName, randomLetters() + randomLetters());
    if (key.empty())
        line.add(keyName, randomLetters() + randomLetters() + randomLetters() + randomLetters());
    if (const DiskResult added = addToNote(disk, file, line.finish()); added != DiskResult::done)
        return added;
    const DiskResult read = readMark(disk, file, mark, key);
    return read == DiskResult::done && !isWhole() ? DiskResult::failed : read;
}

bool FolderNames::tellsWho(const std::string& name) const
{
    const std::string userName = withSmallLetters(textOf(user.filename()));
    return name.find('@') != std::string::npos ||
           (!userName.empty() && withSmallLetters(name).find(userName) != std::string::npos);
}

std::string FolderNames::fingerprintOf(const std::string& name) const
{
    if (isFingerprint(name)) // Nobody has found the folder with that name.
        return name;
    return "{" + inHex(keyedHashOf(key, withSmallLetters(name))).substr(0, 16) + "}";
}

/// The rest has "/" before each name.
std::string FolderNames::withFingerprints(const std::string& rest) const
{
    std::string all;
    for (std::size_t start = 0; start < rest.size();) {
        const std::size_t end = std::min(rest.find('/', start + 1), rest.size());
        const std::string name = rest.substr(start + 1, end - start - 1);
        all += "/" + (tellsWho(name) ? fingerprintOf(name) : name);
        start = end;
    }
    return all;
}

/// What is right beside the folder of the user is the folder of somebody else, and it is called like that person.
std::string FolderNames::wholePath(const fs::path& folder) const
{
    const fs::path users = user.parent_path();
    const auto isUsers = [&](const fs::path& path) {
        return users.has_relative_path() && (path == users || disk.isSameFile(path, users).value_or(false));
    };
    fs::path path = folder.root_path();
    fs::path name = path;
    for (const fs::path& part : folder.relative_path()) {
        const std::string text = textOf(part);
        const bool isPrivate = tellsWho(text) || (!text.empty() && isUsers(path));
        name /= isPrivate ? pathOf(fingerprintOf(text)) : part;
        path /= part;
    }
    return textOf(name);
}

NotedFolder FolderNames::nameOf(const fs::path& path) const
{
    const fs::path given = withOneSeparator(path);
    const bool isStraight = !goesBack(given);
    const fs::path real = isStraight ? withLinksFollowed(disk, given) : disk.resolved(given).lexically_normal();
    const fs::path& folder = isStraight ? given : real;
    for (const auto& [word, stands] : words) {
        auto rest = restInside(stands, folder);
        if (!rest)
            rest = restInside(withLinksFollowed(disk, stands), real);
        if (!rest)
            rest = restInside(disk, stands, real);
        if (!rest) // A link in there leads out, and the user folder has another name in this path.
            rest = restInside(disk, stands, folder);
        if (rest)
            return {std::string(word) + withFingerprints(*rest), mark};
    }
    const std::string whole = wholePath(folder);
    return {whole, hasFingerprint(pathOf(whole)) ? mark : std::string()};
}

fs::path FolderNames::follow(fs::path folder, const fs::path& rest) const
{
    for (const fs::path& part : rest) {
        std::vector<std::string> names;
        if (const std::string wanted = textOf(part); isFingerprint(wanted)) {
            std::vector<std::string> links;
            static_cast<void>(disk.listFolders(folder, names));
            static_cast<void>(disk.listLinksToMissingDrives(folder, links));
            names.insert(names.end(), links.begin(), links.end());
            std::erase_if(names, [&](const std::string& each) { return fingerprintOf(each) != wanted; });
        }
        folder /= names.empty() ? part : pathOf(names.front());
    }
    return folder;
}

std::optional<fs::path> FolderNames::find(const NotedFolder& noted) const
{
    const bool isWhole = !noted.name.starts_with('{');
    const fs::path whole = isWhole ? pathOf(noted.name) : fs::path();
    if (isWhole && !hasFingerprint(whole))
        return whole;
    if (mark.empty() || noted.account != mark)
        return std::nullopt;
    if (isWhole)
        return follow(whole.root_path(), whole.relative_path());
    for (const auto& [word, stands] : words)
        if (const auto rest = restAfter(word, noted.name))
            return follow(stands, pathOf(*rest));
    return std::nullopt;
}

} // namespace iconsequence
