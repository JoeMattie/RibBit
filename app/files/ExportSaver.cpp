#include "ExportSaver.h"
#include "Paths.h"

namespace iconsequence {

namespace {
// Not Disk::isLink(), which also says yes for a file in the folder of a cloud.
bool leadsToAnotherFile(Disk& disk, const std::filesystem::path& file)
{
    if (disk.look(file) != Found::file)
        return false;
    const auto real = disk.resolved(file);
    return real.parent_path() != disk.resolved(file.parent_path()) || !haveSameName(real, file);
}

const SaveProblem isLink{SaveTrouble::other,
                         {ErrorKind::refused, "This name is a link to another file, which stays as it is. Choose "
                                              "another name or another place."}};
} // namespace

ExportSaver::ExportSaver(const juce::File& privateFolder, Disk& usedDisk, Ask askPerson, const juce::File& home)
    : ask(std::move(askPerson)), disk(usedDisk), saver(usedDisk, pathTo(privateFolder), pathTo(home))
{
}

void ExportSaver::save(const juce::File& target, std::function<SaveEnd(FileSaver&)> work,
                       std::function<void(const SaveEnd&)> then)
{
    background.run(
        [this, target, work = std::move(work)] {
            try {
                // A FileSaver would follow the link, but the person was asked about this name, and not about a song.
                return leadsToAnotherFile(disk, pathTo(target)) ? noFile(target, isLink) : work(saver);
            } catch (const std::exception&) { // Such as too little memory. Left alone, it would end the app.
                return noFile(target, {SaveTrouble::other,
                                       {ErrorKind::cannotWrite, "Something went wrong, so nothing was saved."}});
            }
        },
        [this, then = std::move(then)](const SaveEnd& end) {
            constexpr int millisecondsBetweenTries = 10'000;
            if (!end.finished)
                startTimer(millisecondsBetweenTries);
            tellAboutFilesOf(end);
            then(end);
        });
}

void ExportSaver::timerCallback()
{
    if (!background.isRunning()) // A slow drive must not collect a queue of these.
        background.run([this] { return saver.settle(); }, [this](const std::vector<SaveEnd>& news) { tell(news); });
}

void ExportSaver::tell(const std::vector<SaveEnd>& news)
{
    for (const auto& end : news) {
        if (end.finished && end.leftThere.empty())
            ask(questions::saveEndedLater(end), {});
        else
            tellAboutFilesOf(end);
    }
}

void ExportSaver::tellAboutFilesOf(const SaveEnd& end)
{
    const auto giveUp = [this, end] {
        background.run([this, end] { return saver.giveUp(end); },
                       [this](const std::optional<SaveEnd>& left) {
                           if (left)
                               tellAboutFilesOf(*left);
                       });
    };
    const auto wereShown = [this, end] {
        background.run([this, end] { return saver.filesWereShown(end), true; }, [](bool) {});
    };
    if (!end.finished) {
        ask(questions::trouble({.kind = KeeperTrouble::Kind::saveNotFinished, .error = end.error, .save = end}),
            {{}, giveUp});
    } else if (!end.leftThere.empty()) {
        ask(questions::filesLeft(end), {wereShown});
    }
}

SaveEnd noFile(const juce::File& target, const SaveProblem& problem)
{
    return {.file = pathTo(target), .trouble = problem.trouble, .error = problem.error};
}

SaveEnd savePng(FileSaver& saver, const juce::Image& picture, const juce::File& target, const Agreed& agreed)
{
    juce::MemoryOutputStream png;
    if (!picture.isValid() || !juce::PNGImageFormat{}.writeImageToStream(picture, png))
        return noFile(target, {SaveTrouble::other, {ErrorKind::cannotWrite, "The picture could not be made."}});
    return saveBytes(saver, {static_cast<const std::byte*>(png.getData()), png.getDataSize()}, target, agreed);
}

SaveEnd saveBytes(FileSaver& saver, std::span<const std::byte> contents, const juce::File& target, const Agreed& agreed)
{
    return saver.save({.target = pathTo(target),
                       .mayReplace = {.agreed = agreed},
                       .write = [contents](const WriteBytes& write) { return write(contents); },
                       .expectedBytes = contents.size()});
}

} // namespace iconsequence
