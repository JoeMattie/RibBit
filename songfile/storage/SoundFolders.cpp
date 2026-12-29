#include "songfile/storage/SoundFolders.h"

#include "songfile/storage/SongFile.h"

#include <string>
#include <vector>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

Error because(const char* message)
{
    return {ErrorKind::cannotWrite, message};
}

Error somethingElseIsThere()
{
    return because("Something else is in this folder, so it stays.");
}

fs::path withNumber(const fs::path& name, int number)
{
    return number == 1 ? name
                       : pathOf(textOf(name.stem()) + " " + std::to_string(number) + textOf(name.extension()));
}

} // namespace

template <typename Content>
MovedFileOf<Content> moveOwnSound(Disk& disk, FileSaver& saver, const fs::path& folder,
                                  const OwnFileOf<Content>& sound)
{
    MovedFileOf<Content> moved{.end = {.before = sound.file, .file = sound.file}, .sound = {}};
    if (disk.isLink(sound.file)) { // One that says where to go from here would lead to nothing.
        moved.end.trouble = SaveTrouble::other;
        moved.end.error = {ErrorKind::refused,
                           "This " + nounOf<Content>()
                               + " is a link to a file in another place. It can be used, but not moved."};
        return moved;
    }
    if (disk.isSameFile(folder, sound.file.parent_path()) == true) {
        moved.end.renamed = true;
        moved.sound = sound;
        return moved;
    }
    constexpr int highestNumber = 999;
    for (int number = 1; number <= highestNumber; ++number) {
        const fs::path file = folder / withNumber(sound.file.filename(), number);
        const Found there = disk.look(file);
        if ((there == Found::file || there == Found::folder) && number < highestNumber)
            continue;
        moved.end = saver.rename(sound.file, file, sound.content);
        if (moved.end.trouble != SaveTrouble::nameIsTaken) // Another program may have taken it just now.
            break;
    }
    if (moved.end.renamed) {
        moved.sound = sound;
        moved.sound->file = moved.end.file;
    }
    return moved;
}

template MovedFileOf<Instrument> moveOwnSound(Disk&, FileSaver&, const fs::path&, const OwnFileOf<Instrument>&);
template MovedFileOf<NamedEffect> moveOwnSound(Disk&, FileSaver&, const fs::path&, const OwnFileOf<NamedEffect>&);

Status renameSoundFolder(Disk& disk, const fs::path& folder, const fs::path& newFolder)
{
    const fs::path parent = newFolder.parent_path();
    if (disk.look(parent) == Found::folder && !disk.canRenameSafely(parent)) // Its sounds could go with its name.
        return because("Folders cannot be renamed safely on this drive.");
    const DiskResult renamed = disk.rename(folder, newFolder);
    // A network can lose only the answer.
    if (renamed == DiskResult::done ||
        (renamed != DiskResult::taken && disk.look(folder) == Found::nothing && disk.look(newFolder) == Found::folder))
        return Done{};
    switch (renamed) {
    case DiskResult::taken: return because("Something else already has this name. Choose another one.");
    case DiskResult::missing:
    case DiskResult::unreachable: return because("The folder cannot be found. Its drive may have been taken out.");
    case DiskResult::notAllowed: return because("Renaming this folder is not allowed.");
    case DiskResult::locked: return because("This folder is locked.");
    case DiskResult::inUse: return because("Another program uses this folder. Close it there and try again.");
    default: return because("The folder could not be renamed.");
    }
}

Status mayRemoveSoundFolder(Disk& disk, const fs::path& folder)
{
    if (disk.isLink(folder))
        return because("This folder is a link to another place. It can be used, but not deleted.");
    return Done{};
}

Status removeSoundFolder(Disk& disk, const fs::path& folder)
{
    if (auto may = mayRemoveSoundFolder(disk, folder); !may)
        return may;
    if (isDeleted(disk, folder))
        return Done{};
    if (!isMissingOrEmpty(disk, folder))
        return somethingElseIsThere();
    std::vector<FileInFolder> files;
    static_cast<void>(disk.list(folder, files));
    for (const FileInFolder& file : files) {
        if (!isMadeBySystem(file)) // It has come just now.
            return somethingElseIsThere();
        if (const auto content = contentNow(disk, folder / pathOf(file.name)))
            static_cast<void>(disk.removeOurs(folder / pathOf(file.name), *content));
    }
    switch (const DiskResult removed = disk.removeEmptyFolder(folder)) {
    case DiskResult::notAllowed: return because("Deleting this folder is not allowed.");
    case DiskResult::inUse: return because("Another program uses this folder. Close it there and try again.");
    default:
        if (isGone(removed) || isDeleted(disk, folder))
            return Done{};
        return because("The folder could not be deleted.");
    }
}

} // namespace iconsequence
