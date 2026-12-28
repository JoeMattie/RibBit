#include "songfile/storage/SongPlace.h"

#include "songfile/storage/FileNames.h"
#include "songfile/storage/FolderNote.h"
#include "songfile/storage/Places.h"

#include <algorithm>
#include <optional>
#include <string>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;
using Is = SongPlace::Is;
using Brought = FolderNote::Brought;

/// Whether this is what is noted about the file. Nothing while nobody can say.
std::optional<bool> isAbout(Disk& disk, const FolderNames& folders, const Brought& each, const fs::path& file)
{
    const auto home = folders.find(each.from);
    if (!home)
        return folders.markFile().second == DiskResult::done ? std::optional(false) : std::nullopt;
    if (nameInHome(disk, *home, file) == each.nameThere)
        return true;
    return readablePartOf(*home).isCut ? std::nullopt : std::optional(false);
}

bool haveSameName(const std::string& one, const std::string& other)
{
    return withSmallLetters(one) == withSmallLetters(other);
}

/// Whether both names here lead to one file. Many disks do not care about capital letters, but some do. Nothing while
/// nobody can say.
std::optional<bool> isOneFile(Disk& disk, const fs::path& home, const std::string& one, const std::string& other)
{
    if (one == other || !haveSameName(one, other))
        return one == other;
    const fs::path first = home / pathOf(one);
    const fs::path second = home / pathOf(other);
    const auto isOne = disk.isSameFile(first, second);
    if (isOne || (disk.look(first) != Found::nothing && disk.look(second) != Found::nothing))
        return isOne;
    return false;
}

struct Noted {
    std::string name; ///< Here.
    Checksum content;
    bool isReplaced = false; ///< Another file has got its name here later, so that one is in its place.
};

/// All that is noted about this very file, the last one at the end. Nothing while nobody can say.
std::optional<std::vector<Noted>> notedAbout(Disk& disk, const fs::path& home, const UserFolders& user,
                                             const fs::path& file)
{
    std::vector<Noted> all;
    if (home.empty() || file.empty() || nameInHome(disk, home, file))
        return all;
    FolderNote note;
    if (readFolderNote(disk, home, note) != DiskResult::done)
        return std::nullopt;
    const FolderNames folders(disk, user);
    for (const Brought& each : note.brought) {
        const bool hasItsName = pathOf(each.nameThere).filename() == file.filename();
        const auto isIt = hasItsName ? isAbout(disk, folders, each, file) : std::optional(false);
        if (!isIt)
            return std::nullopt;
        for (Noted& before : all) {
            const auto isReplaced = *isIt ? std::optional(false) : isOneFile(disk, home, before.name, each.name);
            if (!isReplaced)
                return std::nullopt;
            before.isReplaced = before.isReplaced || *isReplaced;
        }
        if (*isIt)
            all.push_back({each.name, each.content});
    }
    return all;
}

/// Whether the folder lists something with exactly this name. Nothing when it cannot be listed.
std::optional<bool> lists(Disk& disk, const fs::path& folder, const std::string& name)
{
    std::vector<FileInFolder> files;
    std::vector<std::string> folders;
    if (disk.list(folder, files) != DiskResult::done || disk.listFolders(folder, folders) != DiskResult::done)
        return std::nullopt;
    return std::ranges::find(files, name, &FileInFolder::name) != files.end() ||
           std::ranges::find(folders, name) != folders.end();
}

/// Whether this name from the home folder leads to itself, and not through a link to something else. With other capital
/// letters it is still itself, unless the folder has both. Nothing while nobody can say.
std::optional<bool> leadsToItself(Disk& disk, const fs::path& home, const std::string& name)
{
    const std::string found = nameInHome(disk, home, home / pathOf(name)).value_or(std::string());
    if (found == name || !haveSameName(found, name))
        return found == name;
    const fs::path noted = pathOf(name);
    const fs::path real = pathOf(found);
    fs::path folder = home;
    for (auto one = noted.begin(), other = real.begin(); one != noted.end() && other != real.end(); ++one, ++other) {
        const auto isAnother =
            textOf(*one) == textOf(*other) ? std::optional(false) : lists(disk, folder, textOf(*one));
        if (!isAnother || *isAnother)
            return isAnother ? std::optional(false) : std::nullopt;
        folder /= *other;
    }
    return true;
}

/// The home folder that the path of a file says it is in, or else only the folder around the file. People can always
/// have had links further up.
fs::path startOf(Disk& disk, const fs::path& file)
{
    fs::path start = homeAround(disk, file.parent_path()).value_or(fs::path());
    for (fs::path in = file.parent_path(); start.empty() && in.has_relative_path(); in = in.parent_path())
        if (haveSameName(textOf(in.filename()), std::string(songsInHome))) // Older releases have left no note.
            start = in.parent_path();
    return start.empty() ? file.parent_path() : start;
}

/// For a file that has not come here. Nobody has noted whether there was a link before, so each one counts as new.
/// Disk::isLink() also says yes for a file in the folder of a cloud, so that does not help.
SongPlace lookThere(Disk& disk, const fs::path& file)
{
    const fs::path start = startOf(disk, file);
    const auto isItself = leadsToItself(disk, start, nameBelow(start, file).value_or(std::string()));
    return {.is = !isItself ? Is::nobodyKnows : *isItself ? Is::asBefore : Is::gone};
}

/// The name from the home folder as the path itself says it, without following a link in there.
std::optional<std::string> nameInPath(Disk& disk, const fs::path& home, const fs::path& file)
{
    if (home.empty() || file.empty())
        return std::nullopt;
    const auto name = nameBelow(home, file);
    return name ? name : nameBelow(disk.resolved(home), file);
}

/// The file under the noted name, unless somebody has deleted it or put a link to another one there.
SongPlace lookHere(Disk& disk, const fs::path& home, const std::string& name)
{
    const auto isItself = leadsToItself(disk, home, name);
    if (!isItself.value_or(false))
        return {.is = isItself ? Is::gone : Is::nobodyKnows};
    const fs::path here = disk.resolved(home / pathOf(name));
    Checksum content;
    if (disk.checksum(here, content) == DiskResult::done)
        return {.is = Is::here, .file = here};
    return {.is = isFileDeleted(disk, here) ? Is::gone : Is::nobodyKnows};
}

/// Whether two different songs were brought over under this name, one after the other, because the first one was
/// deleted here. Nobody can tell to which of them a recovered song belongs. Nothing while the note cannot be read.
std::optional<bool> isNotedForTwo(Disk& disk, const fs::path& home, const std::string& name)
{
    FolderNote note;
    if (readFolderNote(disk, home, note) != DiskResult::done)
        return std::nullopt;
    const Brought* first = nullptr;
    for (const Brought& each : note.brought) {
        const auto isIt = isOneFile(disk, home, each.name, name);
        if (!isIt)
            return std::nullopt;
        const bool isFromSame = first && !each.from.name.empty() && each.from == first->from;
        if (*isIt && first && !(isFromSame && each.nameThere == first->nameThere))
            return true;
        first = *isIt ? &each : first;
    }
    return false;
}

/// For a file whose path says that it is in this home folder.
SongPlace lookUnderName(Disk& disk, const fs::path& home, const std::string& name)
{
    const auto isOfTwo = isNotedForTwo(disk, home, name);
    return isOfTwo == false ? lookHere(disk, home, name) : SongPlace{.is = isOfTwo ? Is::gone : Is::nobodyKnows};
}

} // namespace

SongPlace placeOfSong(Disk& disk, const fs::path& home, const UserFolders& user, const fs::path& file)
{
    if (const auto name = nameInPath(disk, home, file))
        return lookUnderName(disk, home, *name);
    const auto noted = notedAbout(disk, home, user, file);
    if (!noted)
        return {.is = Is::nobodyKnows};
    if (noted->empty())
        return lookThere(disk, file);
    Checksum content;
    const bool isRead = disk.checksum(file, content) == DiskResult::done;
    if (!isRead && !isFileDeleted(disk, file))
        return {.is = Is::nobodyKnows};
    // A song that was changed there since then has not come in this state.
    const auto last = std::find_if(noted->rbegin(), noted->rend(),
                                   [&](const Noted& each) { return !isRead || each.content == content; });
    if (last == noted->rend())
        return lookThere(disk, file);
    return last->isReplaced ? SongPlace{.is = Is::gone} : lookHere(disk, home, last->name);
}

bool isStillThere(Disk& disk, const fs::path& home, const fs::path& file)
{
    const auto name = nameInPath(disk, home, file);
    const SongPlace now = name ? lookUnderName(disk, home, *name) : lookThere(disk, file);
    return now.is == Is::asBefore || (now.is == Is::here && now.file == file);
}

std::optional<std::vector<fs::path>> filesFrom(Disk& disk, const fs::path& home, const UserFolders& user,
                                               const fs::path& file)
{
    const auto noted = notedAbout(disk, home, user, file);
    if (!noted)
        return std::nullopt;
    std::vector<fs::path> all;
    for (const Noted& each : *noted)
        if (!each.isReplaced)
            all.push_back(home / pathOf(each.name));
    return all;
}

std::optional<bool> isInOtherHome(Disk& disk, const std::vector<fs::path>& ownHomes, const fs::path& homeInDocuments,
                                  const fs::path& file)
{
    if (std::ranges::any_of(ownHomes, [&](const fs::path& home) { return nameInHome(disk, home, file).has_value(); }))
        return false;
    if (nameInHome(disk, homeInDocuments, file)) // Older releases have left no note there.
        return true;
    const auto around = homeAround(disk, file.parent_path());
    return around ? std::optional(!around->empty()) : std::nullopt;
}

} // namespace iconsequence
