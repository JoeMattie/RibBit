#include "songfile/storage/FileSaver.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace fs = std::filesystem;

FileSaver::Run::Run(Disk& disk, std::unique_ptr<RunFolder> itsFolder)
    : folder(std::move(itsFolder)), saves(disk, folder->notes())
{
}

FileSaver::FileSaver(Disk& usedDisk, fs::path privateFolder) : disk(usedDisk), allFolders(std::move(privateFolder)) {}

FileSaver::~FileSaver()
{
    forgetThoseTold();
    if (own)
        removeWithScratchFiles(*own);
}

bool FileSaver::haveOwn()
{
    if (!own)
        if (auto folder = RunFolder::make(disk, allFolders))
            own = std::make_unique<Run>(disk, std::move(folder));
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

std::vector<SaveEnd> FileSaver::settle()
{
    settleAll();
    for (const SaveEnd& end : news)
        wasTold(end);
    return std::exchange(news, {});
}

void FileSaver::settleAll()
{
    forgetThoseTold();
    if (!earlier) {
        earlier.emplace();
        for (auto& folder : RunFolder::leftBehind(disk, allFolders))
            earlier->push_back(std::make_unique<Run>(disk, std::move(folder)));
    }
    std::erase_if(*earlier, [this](const std::unique_ptr<Run>& run) {
        const std::vector<SaveEnd> ends = run->saves.settle();
        addNews(ends);
        const bool hasNotes = std::ranges::any_of(
            ends, [](const SaveEnd& end) { return !end.finished || !end.leftThere.empty(); });
        if (!hasNotes)
            removeWithScratchFiles(*run);
        return !hasNotes;
    });
    if (own)
        addNews(own->saves.settle());
}

void FileSaver::addNews(const std::vector<SaveEnd>& ends)
{
    for (const SaveEnd& end : ends) {
        const auto before = told.find(end.note);
        const bool isKnown = before != told.end() && before->second.finished == end.finished;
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
        told[end.note] = end;
}

void FileSaver::forgetThoseTold()
{
    std::erase_if(told, [this](const auto& each) { return each.second.finished && forgetSave(disk, each.second); });
}

Status FileSaver::giveUp(const SaveEnd& save)
{
    const Status gone = forgetSave(disk, save);
    if (gone)
        told.erase(save.note);
    return gone;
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
