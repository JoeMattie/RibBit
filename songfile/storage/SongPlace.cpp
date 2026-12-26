#include "songfile/storage/SongPlace.h"

#include "songfile/storage/HomeFiles.h"
#include "songfile/storage/Places.h"

#include <algorithm>
#include <optional>
#include <string>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;
using Is = SongPlace::Is;

/// Nothing while nobody can say.
std::optional<bool> isInOtherHome(Disk& disk, const OwnHomes& homes, const fs::path& file)
{
    if (nameInHome(disk, homes.inDocuments, file)) // Older releases have left no note there.
        return true;
    const auto around = homeAround(disk, file.parent_path());
    return around ? std::optional(!around->empty()) : std::nullopt;
}

/// The names here of everything that came with this content, the one with the same name first.
std::vector<std::string> namesHere(const FolderNote& note, const Checksum& content, const fs::path& file)
{
    std::vector<std::string> names;
    for (const auto& [name, brought] : note.brought)
        if (brought == content)
            names.push_back(name);
    std::ranges::stable_partition(names,
                                  [&](const std::string& name) { return pathOf(name).filename() == file.filename(); });
    return names;
}

SongPlace lookHere(Disk& disk, const HomeOfSongs& home, const Checksum& content, const fs::path& file)
{
    const auto here = [&](const std::string& name, bool isSame) {
        return SongPlace{.is = Is::here, .file = disk.resolved(home.at(name)), .isSame = isSame};
    };
    FolderNote note;
    if (readFolderNote(disk, home.folder, note) != DiskResult::done)
        return {.is = Is::nobodyKnows};
    const std::vector<std::string> names = namesHere(note, content, file);
    std::string changed;
    for (const std::string& name : names) {
        Checksum now;
        const DiskResult read = disk.checksum(home.at(name), now);
        if (read == DiskResult::done && now == content)
            return here(name, true);
        if (read != DiskResult::done && !isFileDeleted(disk, home.at(name)))
            return {.is = Is::nobodyKnows};
        if (read == DiskResult::done && changed.empty())
            changed = name;
    }
    // Somebody can have given it another name, or have copied it here by hand.
    const FilesInHome all = allSongsAt(disk, home);
    const auto equal = SongsByContent(disk, home, all.files).find(content);
    if (!equal.name.empty())
        return here(equal.name, true);
    if (!changed.empty())
        return here(changed, false);
    if (!all.isComplete || !equal.isCertain || equal.isInCloud)
        return {.is = Is::nobodyKnows};
    return {.is = names.empty() ? Is::elsewhere : Is::gone};
}

} // namespace

SongPlace placeOfSong(Disk& disk, const OwnHomes& homes, const fs::path& file)
{
    const auto isIn = [&](const fs::path& home) { return nameInHome(disk, home, file).has_value(); };
    if (file.empty() || homes.forNewSongs.folder.empty() || std::ranges::any_of(homes.all, isIn))
        return {};
    const auto isInOther = isInOtherHome(disk, homes, file);
    const bool isThere = disk.look(file) == Found::file;
    if (!isThere && isFileDeleted(disk, file)) {
        // Without its folder, nobody could save there anyway.
        if (isInOther.value_or(false) || isDeleted(disk, file.parent_path()))
            return {.is = Is::gone};
        const bool canComeBack = isInOther && disk.look(file.parent_path()) == Found::folder;
        return {.is = canComeBack ? Is::itsOwn : Is::nobodyKnows};
    }
    if (isInOther == false)
        return {.is = isThere ? Is::itsOwn : Is::nobodyKnows};
    Checksum content;
    if (disk.checksum(file, content) != DiskResult::done)
        return {.is = Is::nobodyKnows};
    // So its drive is in. A folder around it that still keeps the app out has never been a home folder.
    if (!isInOther && !isInOtherHome(disk, homes, file).value_or(false))
        return {};
    return lookHere(disk, homes.forNewSongs, content, file);
}

} // namespace iconsequence
