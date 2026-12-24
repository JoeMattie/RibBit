#include "songfile/storage/LeftCopies.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

/// Whether this song is in its own file already, so that nobody has to be asked.
bool isSaved(Disk& disk, const RecoveryCopy& copy, const std::vector<SaveEnd>& ends)
{
    Checksum content;
    if (disk.checksum(copy.file, content) != DiskResult::done)
        return false;
    // The copy may be from before the song got its file, so its saves count too. A project file that was exported does
    // not: the song's own file is still an older one then.
    std::vector<fs::path> places{copy.facts.original};
    for (const SaveEnd& end : ends)
        if (end.saved && end.newestCopy)
            places.push_back(end.file);
    return std::ranges::any_of(places, [&](const fs::path& place) {
        Checksum there;
        return !place.empty() && disk.checksum(place, there) == DiskResult::done && there == content;
    });
}

std::optional<fs::file_time_type> lastChange(Disk& disk, const fs::path& file)
{
    std::vector<FileInFolder> files;
    if (file.empty() || disk.list(file.parent_path(), files) != DiskResult::done)
        return std::nullopt;
    const auto found = std::ranges::find(files, textOf(file.filename()), &FileInFolder::name);
    return found == files.end() ? std::nullopt : std::optional(found->changed);
}

} // namespace

SongFolder::SongFolder(Disk& disk, std::unique_ptr<RunFolder> folder)
    : copies(disk, std::move(folder)), saves(disk, copies.notes())
{
    saves.dropCopies = [this](std::uint64_t newest) { return copies.drop(newest); };
}

LeftBehind findLeftBehind(Disk& disk, const fs::path& allFolders)
{
    LeftBehind left;
    for (auto& itsFolder : RunFolder::leftBehind(disk, allFolders)) {
        const auto folder = std::make_shared<SongFolder>(disk, std::move(itsFolder));
        const auto ends = folder->saves.settle();
        if (!ends || !folder->copies.isReadable())
            continue; // Nothing in it changes, and the next start looks again.
        for (const SaveEnd& end : *ends)
            if (!end.finished || !end.leftThere.empty())
                left.saves.push_back({folder, end});

        const auto copy = folder->copies.newestCopy();
        if (copy && !isSaved(disk, *copy, *ends)) {
            left.copies.push_back({.title = copy->facts.title,
                                   .secondsSince1970 = copy->facts.secondsSince1970,
                                   .original = copy->facts.original,
                                   .originalSaved = lastChange(disk, copy->facts.original),
                                   .copy = copy->file,
                                   .keepOriginal = copy->facts.keepOriginal,
                                   .number = copy->number,
                                   .folder = folder});
            continue;
        }
        if (copy)
            static_cast<void>(folder->copies.drop(copy->number));
        folder->copies.removeIfEmpty();
    }
    return left;
}

} // namespace iconsequence
