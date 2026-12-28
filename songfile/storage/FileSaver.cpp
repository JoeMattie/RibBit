#include "songfile/storage/FileSaver.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace fs = std::filesystem;

FileSaver::Run::Run(Disk& disk, std::unique_ptr<RunFolder> itsFolder, const fs::path& home)
    : folder(std::move(itsFolder)), saves(disk, folder->notes(), home)
{
    saves.otherNotes = [this] { return folder->notesOfOthers(); };
}

FileSaver::FileSaver(Disk& usedDisk, fs::path privateFolder, fs::path homeOfSongs)
    : disk(usedDisk), allFolders(std::move(privateFolder)), home(std::move(homeOfSongs))
{
}

FileSaver::~FileSaver()
{
    if (own)
        removeWithScratchFiles(*own);
}

bool FileSaver::haveOwn()
{
    if (!own)
        if (auto folder = RunFolder::make(disk, allFolders))
            own = std::make_unique<Run>(disk, std::move(folder), home);
    return own != nullptr;
}

std::optional<SaveProblem> FileSaver::whyNot(const fs::path& target, std::uint64_t bytes)
{
    return whyNotSave(disk, target, bytes);
}

SaveEnd FileSaver::save(const FileToSave& file)
{
    settleAll();
    if (!haveOwn())
        return {.file = file.target, .trouble = SaveTrouble::other, .error = cannotStart(DiskResult::failed)};
    SaveEnd end = own->saves.save(file);
    wasTold(end); // The caller does that.
    return end;
}

RenameEnd FileSaver::rename(const fs::path& file, const fs::path& newFile, const Checksum& content)
{
    settleAll();
    if (!haveOwn())
        return {.before = file,
                .file = file,
                .trouble = SaveTrouble::other,
                .error = cannotStart(DiskResult::failed),
                .reason = DiskResult::failed};
    return own->saves.rename(file, newFile, content);
}

std::vector<SaveEnd> FileSaver::settle()
{
    settleAll();
    for (const SaveEnd& end : news)
        wasTold(end);
    return std::exchange(news, {});
}

void FileSaver::settleAll()
{
    if (!earlier) {
        earlier.emplace();
        for (auto& folder : RunFolder::leftBehind(disk, allFolders).value_or(std::vector<std::unique_ptr<RunFolder>>{}))
            earlier->push_back(std::make_unique<Run>(disk, std::move(folder), home));
    }
    std::erase_if(*earlier, [this](const std::unique_ptr<Run>& run) {
        const auto ends = run->saves.settle();
        if (!ends)
            return false;
        addNews(*ends);
        const bool hasNotes = std::ranges::any_of(
            *ends, [](const SaveEnd& end) { return !end.finished || !end.leftThere.empty(); });
        if (!hasNotes)
            removeWithScratchFiles(*run);
        return !hasNotes;
    });
    if (own)
        addNews(own->saves.settle().value_or(std::vector<SaveEnd>{}));
}

void FileSaver::addNews(const std::vector<SaveEnd>& ends)
{
    for (const SaveEnd& end : ends) {
        const auto before = told.find(end.note);
        const bool isKnown = before != told.end() && before->second == end.finished;
        const bool isWaiting = std::ranges::find(news, end.note, &SaveEnd::note) != news.end();
        const bool hasSomethingToSay = !end.finished || !end.leftThere.empty() || before != told.end();
        if (hasSomethingToSay && !isKnown && !isWaiting)
            news.push_back(end);
    }
}

void FileSaver::wasTold(const SaveEnd& end)
{
    if (end.finished && end.leftThere.empty())
        told.erase(end.note);
    else
        told[end.note] = end.finished;
}

FileSaver::Run* FileSaver::runOf(const SaveEnd& save)
{
    const auto isItsRun = [&](const std::unique_ptr<Run>& run) {
        return run && run->folder->notes() == save.note.parent_path();
    };
    if (isItsRun(own))
        return own.get();
    if (!earlier)
        return nullptr;
    const auto found = std::ranges::find_if(*earlier, isItsRun);
    return found == earlier->end() ? nullptr : found->get();
}

std::optional<SaveEnd> FileSaver::giveUp(const SaveEnd& save)
{
    Run* const run = runOf(save);
    auto end = run ? run->saves.giveUp(save) : std::nullopt;
    if (end && end->leftThere.empty())
        filesWereShown(*end); // There are none.
    return end;
}

void FileSaver::filesWereShown(const SaveEnd& save)
{
    if (save.finished && forgetSave(disk, save))
        told.erase(save.note);
}

fs::path FileSaver::scratchFolder()
{
    return haveOwn() ? own->folder->path() : fs::path();
}

void FileSaver::removeWithScratchFiles(Run& run)
{
    std::vector<FileInFolder> files;
    static_cast<void>(disk.list(run.folder->path(), files));
    for (const FileInFolder& file : files)
        if (file.name.starts_with("export-") && file.name.ends_with(".tmp"))
            static_cast<void>(disk.remove(run.folder->path() / pathOf(file.name)));
    run.folder->removeIfEmpty();
}

} // namespace iconsequence
