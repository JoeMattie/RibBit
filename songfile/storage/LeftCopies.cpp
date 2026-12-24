#include "songfile/storage/LeftCopies.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

/// Whether this song is in its own file already, so that nobody has to be asked.
bool isSaved(Disk& disk, const RecoveryCopy& copy)
{
    Checksum content;
    Checksum there;
    return !copy.facts.original.empty() && disk.checksum(copy.file, content) == DiskResult::done &&
           disk.checksum(copy.facts.original, there) == DiskResult::done && there == content;
}

std::optional<fs::file_time_type> lastChange(Disk& disk, const fs::path& file)
{
    std::vector<FileInFolder> files;
    if (file.empty() || disk.list(file.parent_path(), files) != DiskResult::done)
        return std::nullopt;
    const auto found = std::ranges::find(files, textOf(file.filename()), &FileInFolder::name);
    return found == files.end() ? std::nullopt : std::optional(found->changed);
}

struct EarlierRun {
    std::shared_ptr<SongFolder> folder;
    std::optional<std::vector<SaveEnd>> ends; ///< Nothing when the app cannot look.
};

bool isOver(const SaveEnd& end)
{
    return end.finished && end.leftThere.empty();
}

/// A save in one folder can wait for a newer one in another. So what is not over is settled once more.
std::vector<EarlierRun> settleAll(Disk& disk, const fs::path& allFolders)
{
    std::vector<EarlierRun> runs;
    for (auto& itsFolder : RunFolder::leftBehind(disk, allFolders)) {
        const auto folder = std::make_shared<SongFolder>(disk, std::move(itsFolder));
        runs.push_back({folder, folder->saves.settle()});
    }
    for (EarlierRun& run : runs) {
        if (runs.size() == 1 || !run.ends || std::ranges::all_of(*run.ends, isOver))
            continue;
        const auto again = run.folder->saves.settle();
        if (!again)
            continue;
        std::erase_if(*run.ends, [](const SaveEnd& end) { return !isOver(end); });
        run.ends->insert(run.ends->end(), again->begin(), again->end());
    }
    return runs;
}

} // namespace

SongFolder::SongFolder(Disk& disk, std::unique_ptr<RunFolder> folder)
    : copies(disk, std::move(folder)), saves(disk, copies.notes())
{
    saves.dropCopies = [this](std::uint64_t newest, const fs::path& file) { return copies.saved(newest, file); };
    saves.otherNotes = [this] { return copies.notesOfOthers(); };
}

LeftBehind findLeftBehind(Disk& disk, const fs::path& allFolders)
{
    LeftBehind left;
    for (const auto& [folder, ends] : settleAll(disk, allFolders)) {
        if (!ends || !(folder->copies.isReadable() || folder->copies.look()))
            continue; // Nothing in it changes, and the next start looks again.
        std::vector<NotedSave> notedSaves;
        for (const SaveEnd& end : *ends) {
            notedSaves.push_back(
                {.copyNumber = end.newestCopy, .file = end.file, .saved = end.saved, .finished = end.finished});
            if (!isOver(end))
                left.saves.push_back({folder, end});
        }

        const auto copy = folder->copies.newestCopy(notedSaves);
        if (copy && !isSaved(disk, *copy)) {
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
