#include "songfile/storage/LeftCopies.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

/// Whether this song is safe in its own file already, so that nobody has to be asked.
bool isSaved(Disk& disk, const RecoveryCopy& copy)
{
    Checksum content;
    Checksum there;
    return !copy.facts.original.empty() && disk.checksum(copy.file, content) == DiskResult::done &&
           disk.checksum(copy.facts.original, there) == DiskResult::done && there == content &&
           sharesItsData(disk, copy.facts.original) == false;
}

std::optional<fs::file_time_type> lastChange(Disk& disk, const fs::path& file)
{
    std::vector<FileInFolder> files;
    if (file.empty() || disk.list(file.parent_path(), files) != DiskResult::done)
        return std::nullopt;
    const auto found = std::ranges::find(files, textOf(file.filename()), &FileInFolder::name);
    return found == files.end() ? std::nullopt : found->changed;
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
std::vector<EarlierRun> settleAll(Disk& disk, std::vector<std::unique_ptr<RunFolder>> folders, const fs::path& home)
{
    std::vector<EarlierRun> runs;
    for (auto& itsFolder : folders) {
        const auto folder = std::make_shared<SongFolder>(disk, std::move(itsFolder), home);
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

LeftCopy leftCopyOf(Disk& disk, const RecoveryCopy& copy, const std::shared_ptr<SongFolder>& folder)
{
    return {.title = copy.facts.title,
            .secondsSince1970 = copy.facts.secondsSince1970,
            .original = copy.facts.original,
            .originalSaved = lastChange(disk, copy.facts.original),
            .copy = copy.file,
            .keepOriginal = copy.facts.keepOriginal,
            .protectedFile = copy.facts.protectedFile,
            .originalUnknown = copy.facts.originalUnknown,
            .trackLockWasSwitched = copy.facts.trackLockWasSwitched,
            .openAs = copy.facts.openAs,
            .number = copy.number,
            .folder = folder};
}

void lookInto(Disk& disk, const EarlierRun& run, LeftBehind& left)
{
    const auto& [folder, ends] = run;
    const bool allIsKnown = ends && (folder->copies.isReadable() || folder->copies.look());
    std::vector<NotedSave> notedSaves;
    for (const SaveEnd& end : ends.value_or(std::vector<SaveEnd>{})) {
        notedSaves.push_back(
            {.copyNumber = end.newestCopy, .file = end.file, .saved = end.saved, .finished = end.finished});
        if (!isOver(end) && (allIsKnown || !end.file.empty()))
            left.saves.push_back({folder, end});
    }
    if (!allIsKnown) {
        notedSaves.push_back({.finished = false});
        left.notReadable.push_back(folder->copies.path());
    }

    const auto newest = folder->copies.newestCopy(notedSaves);
    if (!newest) {
        if (allIsKnown)
            left.notReadable.push_back(folder->copies.path());
        return;
    }
    const auto& copy = newest.value();
    if (copy && allIsKnown) {
        left.notReadable.insert(left.notReadable.end(), copy->newerNotReadable.begin(), copy->newerNotReadable.end());
        if (!copy->canBeRead)
            left.notReadable.push_back(copy->file);
    }
    if (copy && !isSaved(disk, *copy)) {
        left.copies.push_back(leftCopyOf(disk, *copy, folder));
        left.copies.back().otherWorkStays = !allIsKnown || !copy->newerNotReadable.empty();
        return;
    }
    if (copy)
        static_cast<void>(folder->copies.drop(copy->number));
    if (allIsKnown)
        folder->copies.removeIfEmpty();
}

} // namespace

SongFolder::SongFolder(Disk& disk, std::unique_ptr<RunFolder> folder, const fs::path& home)
    : copies(disk, std::move(folder), home), saves(disk, copies.notes(), home)
{
    saves.dropCopies = [this](std::uint64_t newest, const fs::path& file) { return copies.saved(newest, file); };
    saves.otherNotes = [this] { return copies.notesOfOthers(); };
}

LeftBehind findLeftBehind(Disk& disk, const fs::path& allFolders, const fs::path& home)
{
    LeftBehind left;
    auto folders = RunFolder::leftBehind(disk, allFolders, &left.notReadable);
    if (!folders) {
        left.notReadable.push_back(allFolders);
        return left;
    }
    for (const EarlierRun& run : settleAll(disk, std::move(*folders), home))
        lookInto(disk, run, left);
    return left;
}

Result<LeftCopy> moveToOwnFolder(Disk& disk, const fs::path& allFolders, LeftCopy copy, const fs::path& home)
{
    auto made = RunFolder::make(disk, allFolders);
    if (!made)
        return cannotStart(DiskResult::failed);
    const auto own = std::make_shared<SongFolder>(disk, std::move(made), home);
    const CopyFacts facts{.title = copy.title,
                          .original = copy.original,
                          .keepOriginal = copy.keepOriginal,
                          .protectedFile = copy.protectedFile,
                          .originalUnknown = copy.originalUnknown,
                          .trackLockWasSwitched = copy.trackLockWasSwitched,
                          .openAs = copy.openAs,
                          .secondsSince1970 = copy.secondsSince1970};
    const auto moved = own->copies.take({.file = copy.copy, .number = copy.number, .facts = facts});
    if (!moved) {
        own->copies.removeIfEmpty();
        return moved.error();
    }
    static_cast<void>(copy.folder->copies.drop(copy.number)); // The older ones that are still there.
    copy.folder->copies.removeIfEmpty();
    copy.copy = moved.value();
    copy.folder = own;
    copy.otherWorkStays = false;
    return copy;
}

} // namespace iconsequence
