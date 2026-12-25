#include "SoundExport.h"
#include "DriveName.h"
#include "Paths.h"
#include "export/render/BackgroundJob.h"
#include "export/render/HeardSong.h"

namespace iconsequence {

namespace {
constexpr double partForSound = 0.9; // The rest is for writing the file.

SaveEnd noFile(const juce::File& target, const SaveProblem& problem)
{
    return {.file = pathTo(target), .trouble = problem.trouble, .error = problem.error};
}

// The sound is kept in the app's own folder until the file is written, so two drives can be too full.
SaveProblem notEnoughSpace(const juce::File& place, std::uint64_t bytes)
{
    constexpr std::uint64_t megabyte = 1'000'000;
    const auto name = driveNameOf(place);
    const auto drive = name.isEmpty() ? juce::String{"this drive"} : questions::quoted(name);
    const auto text = "Not enough space on " + drive + ". This export needs about " +
                      juce::String{(bytes + megabyte - 1) / megabyte} + " MB there.";
    return {SaveTrouble::driveIsFull, {ErrorKind::cannotWrite, text.toStdString()}};
}

std::uint64_t bytesOfFile(std::int64_t frames, const ExportChoices& choices)
{
    return choices.format == SoundFormat::mp3 ? mp3Bytes(frames, choices.mp3Quality)
                                              : wavBytes(frames, choices.wavQuality);
}
} // namespace

SoundExport::SoundExport(const juce::File& privateFolder, Disk& usedDisk, Mp3EncoderMaker encoderMaker)
    : disk(usedDisk), makeEncoder(std::move(encoderMaker)), saver(usedDisk, pathTo(privateFolder))
{
}

SoundExport::~SoundExport()
{
    cancel();
}

std::optional<Error> SoundExport::whyNoMp3() const
{
    const auto encoder = makeEncoder(kilobitsPerSecond(Mp3Quality::high));
    return encoder ? std::nullopt : std::optional{encoder.error()};
}

void SoundExport::start(SongState song, const ExportChoices& choices, const juce::File& target, const Agreed& agreed,
                        std::function<void(const SaveEnd&)> then)
{
    jassert(!running);
    running = true;
    name = target.getFileName();
    leftOutText = questions::leftOut(leftOutTracks(*song));
    fraction = 0;
    shouldCancel = false;
    background.run(
        [this, song = std::move(song), choices, target, agreed]() -> Result<SaveEnd> {
            try {
                return makeFile(*song, choices, target, agreed);
            } catch (const std::exception&) { // Such as too little memory. Left alone, it would end the app.
                return noFile(target, {SaveTrouble::other,
                                       {ErrorKind::cannotWrite, "Something went wrong, so the export was stopped."}});
            }
        },
        [this, target, then = std::move(then)](const Result<SaveEnd>& made) {
            constexpr int millisecondsBetweenTries = 10'000;
            running = false;
            const auto end = made ? made.value() : noFile(target, {SaveTrouble::cancelled, made.error()});
            if (!made && made.error().kind == ErrorKind::refused)
                ask(questions::nothingToExport(made.error()), {});
            if (!end.finished)
                startTimer(millisecondsBetweenTries);
            tellAboutFilesOf(end);
            then(end);
        });
}

Result<SaveEnd> SoundExport::makeFile(const Song& song, const ExportChoices& choices, const juce::File& target,
                                      const Agreed& agreed)
{
    const JobControl job{.onProgress = [this](double done) { fraction = done; },
                         .shouldCancel = [this] { return shouldCancel.load(); }};
    const ExportSoundOptions options{.end = choices.songEnd, .scratchFolder = saver.scratchFolder()};
    if (options.scratchFolder.empty())
        return noFile(target, {SaveTrouble::other, cannotStart(DiskResult::failed)});

    // Whatever can be known now is said before the long work.
    const auto path = pathTo(target);
    const auto scratch = fileOf(options.scratchFolder);
    const auto mostFrames = mostFramesOf(song, options);
    const std::uint64_t soundBytes = scratchBytes(mostFrames), mostFileBytes = bytesOfFile(mostFrames, choices);
    const auto isOneDrive = driveNameOf(scratch) == driveNameOf(target);
    const auto bytesAtTarget = mostFileBytes + (isOneDrive ? soundBytes : 0);
    if (const auto problem = saver.whyNot(path, bytesAtTarget))
        return noFile(target,
                      problem->trouble == SaveTrouble::driveIsFull ? notEnoughSpace(target, bytesAtTarget) : *problem);
    const auto soundFits = [&] { return disk.freeSpace(options.scratchFolder).value_or(soundBytes) >= soundBytes; };
    if (!soundFits())
        return noFile(target, notEnoughSpace(scratch, soundBytes));
    if (!agreed && disk.look(disk.resolved(path)) != Found::nothing)
        return noFile(target,
                      {SaveTrouble::nameIsTaken, {ErrorKind::cannotWrite, "There is already a file with this name."}});

    auto rendered = renderForExport(song, options, partOf(job, 0, partForSound));
    if (!rendered) {
        const auto& why = rendered.error();
        if (why.kind == ErrorKind::cancelled || why.kind == ErrorKind::refused)
            return why;
        // Its own file is gone again, so this shows whether something else has filled the drive.
        return noFile(target, soundFits() ? SaveProblem{SaveTrouble::other, why} : notEnoughSpace(scratch, soundBytes));
    }
    auto sound = std::move(rendered).value();
    const auto writeFile = [&](const WriteBytes& writeBytes) {
        return write(sound, choices, tagsOf(song), writeBytes, partOf(job, partForSound, 1));
    };
    const auto fileBytes = bytesOfFile(sound.frames(), choices);
    auto end = saver.save({.target = path,
                           .mayReplace = {.agreed = agreed},
                           .write = writeFile,
                           .expectedBytes = fileBytes,
                           .shouldCancel = job.shouldCancel});
    if (end.trouble == SaveTrouble::driveIsFull)
        end.error = notEnoughSpace(target, fileBytes).error;
    return end;
}

Status SoundExport::write(RenderedSong& sound, const ExportChoices& choices, const SongTags& tags,
                          const WriteBytes& writeBytes, const JobControl& job) const
{
    if (choices.format == SoundFormat::wav)
        return writeWav(sound, choices.wavQuality, tags, writeBytes, job);
    const auto encoder = makeEncoder(kilobitsPerSecond(choices.mp3Quality));
    if (!encoder)
        return encoder.error();
    return writeMp3(sound, *encoder.value(), tags, writeBytes, job);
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
