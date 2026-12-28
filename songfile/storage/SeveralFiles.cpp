#include "songfile/storage/SeveralFiles.h"

#include "songfile/storage/FileNames.h"
#include "songfile/storage/SafeSave.h"

#include <map>
#include <memory>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

SaveProblem because(DiskResult reason, const char* message)
{
    return {SaveTrouble::other, {ErrorKind::cannotWrite, message}, reason};
}

std::optional<SaveProblem> problemWithFolder(Disk& disk, const fs::path& from, const fs::path& to)
{
    if (disk.look(to) != Found::folder)
        return because(DiskResult::unreachable, "The folder is not there any more, or its drive has been taken out.");
    const std::string drive = disk.numberOfDrive(from);
    const std::string newDrive = disk.numberOfDrive(to);
    if (!drive.empty() && !newDrive.empty() && drive != newDrive)
        return because(DiskResult::otherDrive, "The folder is on another drive.");
    if (!disk.canRenameSafely(to))
        return SaveProblem{SaveTrouble::driveIsNotSafe,
                           {ErrorKind::cannotWrite, "Files cannot be moved or renamed safely on this drive."}};
    return std::nullopt;
}

std::optional<SaveProblem> problemWithName(Disk& disk, const FileStep& step)
{
    if (isPathTooLong(step.newFile))
        return SaveProblem{SaveTrouble::other, {ErrorKind::cannotWrite, "The path would be too long."}};
    const Found there = disk.look(step.newFile);
    if (there == Found::unreachable)
        return because(DiskResult::unreachable, "The folder is not there any more, or its drive has been taken out.");
    // When only its capitals change, many drives find the file itself under the new name.
    const auto isItself = [&] {
        return step.newFile.parent_path() == step.file.parent_path() &&
               isSameFileName(textOf(step.newFile.filename()), textOf(step.file.filename())) &&
               !disk.isLink(step.newFile) && disk.isSameFile(step.file, step.newFile) != false;
    };
    if (there == Found::folder || (there == Found::file && !isItself()))
        return SaveProblem{SaveTrouble::nameIsTaken,
                           {ErrorKind::cannotWrite, "There is already a file with this name."},
                           DiskResult::taken};
    return std::nullopt;
}

/// The work while it runs. It keeps itself until the last step has answered.
struct Work : std::enable_shared_from_this<Work> {
    Work(std::vector<FileStep> itsSteps, SeveralFilesParts itsParts,
         std::function<void(const SeveralFilesEnd&)> itsThen)
        : steps(std::move(itsSteps)), parts(std::move(itsParts)), then(std::move(itsThen))
    {
    }

    void begin()
    {
        parts.onOtherThread([&disk = parts.disk, all = steps] { return whatIsInTheWay(disk, all); },
                            [work = shared_from_this()](const std::optional<FileThatStays>& found) {
                                work->end.inTheWay = found;
                                if (found)
                                    work->then(work->end);
                                else
                                    work->goOn();
                            });
    }

    void goOn()
    {
        if (next == steps.size())
            return then(end);
        const FileStep step = steps[next++];
        parts.doStep(step, [work = shared_from_this(), step](const std::optional<SaveProblem>& problem) {
            if (problem)
                work->end.stayed.push_back({step, *problem});
            else
                work->end.done.push_back(step);
            work->goOn();
        });
    }

    const std::vector<FileStep> steps;
    const SeveralFilesParts parts;
    const std::function<void(const SeveralFilesEnd&)> then;
    SeveralFilesEnd end = {};
    std::size_t next = 0;
};

} // namespace

std::vector<FileStep> SeveralFilesEnd::left() const
{
    std::vector<FileStep> steps;
    for (const FileThatStays& file : stayed)
        if (file.why.reason != DiskResult::missing)
            steps.push_back(file.step);
    return steps;
}

std::optional<FileThatStays> whatIsInTheWay(Disk& disk, const std::vector<FileStep>& steps)
{
    std::map<std::pair<fs::path, fs::path>, std::optional<SaveProblem>> folders; // Asked once, not for each file.
    for (const FileStep& step : steps) {
        const fs::path from = step.file.parent_path();
        if (disk.look(step.file) == Found::unreachable)
            return FileThatStays{step, because(DiskResult::unreachable, "Its folder or drive is not there any more.")};
        if (step.newFile.empty())
            continue;
        if (auto problem = whyItMustStay(disk, step.file)) // It says more than what is wrong with the folder.
            return FileThatStays{step, std::move(*problem)};
        const fs::path to = step.newFile.parent_path();
        const auto [folder, isNew] = folders.try_emplace({from, to});
        if (isNew)
            folder->second = problemWithFolder(disk, from, to);
        if (folder->second)
            return FileThatStays{step, *folder->second};
        if (auto problem = problemWithName(disk, step))
            return FileThatStays{step, std::move(*problem)};
    }
    return std::nullopt;
}

std::optional<SaveProblem> problemOf(const RenameEnd& end)
{
    return end.renamed ? std::nullopt : std::optional(SaveProblem{end.trouble, end.error, end.reason});
}

void changeSeveral(std::vector<FileStep> steps, SeveralFilesParts parts,
                   std::function<void(const SeveralFilesEnd&)> then)
{
    std::make_shared<Work>(std::move(steps), std::move(parts), std::move(then))->begin();
}

} // namespace iconsequence
