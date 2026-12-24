#include "SoundExport.h"
#include "Paths.h"
#include "export/render/BackgroundJob.h"
#include "export/render/RenderForExport.h"
#include "export/wav/WavExport.h"

namespace iconsequence {

namespace {
constexpr auto quality = WavQuality::bits16;
constexpr double partForSound = 0.9; // The rest is for writing the file.

SaveEnd noFile(const std::filesystem::path& target, const SaveProblem& problem)
{
    return {.file = target, .trouble = problem.trouble, .error = problem.error};
}

SaveProblem problemOf(const Error& error)
{
    return {error.kind == ErrorKind::cancelled ? SaveTrouble::cancelled : SaveTrouble::other, error};
}
} // namespace

SoundExport::SoundExport(const juce::File& privateFolder, Disk& usedDisk)
    : disk(usedDisk), saver(usedDisk, pathTo(privateFolder))
{
}

SoundExport::~SoundExport()
{
    cancel();
}

void SoundExport::start(SongState song, const juce::File& target, const Agreed& agreed,
                        std::function<void(const SaveEnd&)> then)
{
    jassert(!running);
    running = true;
    name = target.getFileName();
    fraction = 0;
    shouldCancel = false;
    background.run(
        [this, song = std::move(song), path = pathTo(target), agreed] {
            try {
                return makeFile(*song, path, agreed);
            } catch (const std::exception&) { // Such as too little memory. Left alone, it would end the app.
                return noFile(path, {SaveTrouble::other,
                                     {ErrorKind::cannotWrite, "Something went wrong, so the export was stopped."}});
            }
        },
        [this, then = std::move(then)](const SaveEnd& end) {
            constexpr int millisecondsBetweenTries = 10'000;
            running = false;
            if (!end.finished)
                startTimer(millisecondsBetweenTries);
            tellAboutFilesOf(end);
            then(end);
        });
}

SaveEnd SoundExport::makeFile(const Song& song, const std::filesystem::path& target, const Agreed& agreed)
{
    const JobControl job{.onProgress = [this](double done) { fraction = done; },
                         .shouldCancel = [this] { return shouldCancel.load(); }};
    const ExportSoundOptions options{.scratchFolder = saver.scratchFolder()};

    // Whatever can be known now is said before the long work.
    if (const auto problem = saver.whyNot(target, wavBytes(mostFramesOf(song, options), quality)))
        return noFile(target, *problem);
    if (!agreed && disk.look(disk.resolved(target)) != Found::nothing)
        return noFile(target,
                      {SaveTrouble::nameIsTaken, {ErrorKind::cannotWrite, "There is already a file with this name."}});
    if (options.scratchFolder.empty())
        return noFile(target, {SaveTrouble::other, cannotStart(DiskResult::failed)});

    auto rendered = renderForExport(song, options, partOf(job, 0, partForSound));
    if (!rendered)
        return noFile(target, problemOf(rendered.error()));
    auto sound = std::move(rendered).value();
    const auto write = [&](const WriteBytes& writeBytes) {
        return writeWav(sound, quality, tagsOf(song), writeBytes, partOf(job, partForSound, 1));
    };
    return saver.save({.target = target,
                       .mayReplace = {.agreed = agreed},
                       .write = write,
                       .expectedBytes = wavBytes(sound.frames(), quality),
                       .shouldCancel = job.shouldCancel});
}

// What an export has left

void SoundExport::timerCallback()
{
    if (!background.isRunning()) // A slow drive must not collect a queue of these.
        background.run([this] { return saver.settle(); }, [this](const std::vector<SaveEnd>& news) { tell(news); });
}

void SoundExport::tell(const std::vector<SaveEnd>& news)
{
    for (const auto& end : news) {
        if (end.finished && end.leftThere.empty())
            ask(questions::saveEndedLater(end), {});
        else
            tellAboutFilesOf(end);
    }
}

void SoundExport::tellAboutFilesOf(const SaveEnd& end)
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

} // namespace iconsequence
