#include "SoundExport.h"
#include "DriveName.h"
#include "Paths.h"
#include "export/render/BackgroundJob.h"
#include "export/render/HeardSong.h"

namespace iconsequence {

namespace {
constexpr double partForSound = 0.9; // The rest is for writing the file.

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
    return choices.format == ExportFormat::mp3 ? mp3Bytes(frames, choices.mp3Quality)
                                               : wavBytes(frames, choices.wavQuality);
}
} // namespace

SoundExport::SoundExport(const juce::File& privateFolder, Disk& usedDisk, Mp3EncoderMaker encoderMaker,
                         CoverMaker coverMaker)
    : disk(usedDisk),
      makeEncoder(std::move(encoderMaker)),
      makeCover(std::move(coverMaker)),
      exports(privateFolder, usedDisk,
              [this](Question question, auto then) { ask(std::move(question), std::move(then)); })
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
    exportedLoudness.reset();
    fraction = 0;
    shouldCancel = false;
    const auto drawCover = choices.format == ExportFormat::mp3 ? coverMaker() : DrawCover{};
    exports.save(
        target,
        [this, song = std::move(song), drawCover, choices, target, agreed](FileSaver& saver) {
            return makeFile(saver, *song, drawCover, choices, target, agreed);
        },
        [this, then = std::move(then)](const SaveEnd& end) {
            running = false;
            if (end.trouble == SaveTrouble::cancelled && end.error.kind == ErrorKind::refused) // Nothing can be heard.
                ask(questions::nothingToExport(end.error), {});
            then(end);
        });
}

// The export draws it on its own thread, with the skin that the app has now. The sound counts. Nobody loses an export
// because of its cover.
SoundExport::DrawCover SoundExport::coverMaker() const
{
    return [this, digits = songs::digitShapes(), palette = look::palette()](const Song& song) {
        try {
            return makeCover(song, digits, *palette);
        } catch (const std::exception&) { // Such as too little memory
            return std::vector<std::byte>{};
        }
    };
}

SaveEnd SoundExport::makeFile(FileSaver& saver, const Song& song, const DrawCover& drawCover,
                              const ExportChoices& choices, const juce::File& target, const Agreed& agreed)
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
            return noFile(target, {SaveTrouble::cancelled, why}); // Whatever the place.
        // Its own file is gone again, so this shows whether something else has filled the drive.
        return noFile(target, soundFits() ? SaveProblem{SaveTrouble::other, why} : notEnoughSpace(scratch, soundBytes));
    }
    auto sound = std::move(rendered).value();
    const ExportLoudness measuredLoudness = sound.loudness();
    auto tags = tagsOf(song);
    auto fileBytes = bytesOfFile(sound.frames(), choices);
    if (drawCover) {
        constexpr int spare = 1'000'000; // The size of the sound is an estimate, and the texts are not in it.
        tags.cover = drawCover(song);
        if (saver.whyNot(path, fileBytes + tags.cover.size() + spare)) // Then it goes without, which needs less space.
            tags.cover.clear();
        fileBytes += tags.cover.size();
    }
    const auto writeFile = [&](const WriteBytes& writeBytes) {
        return write(sound, choices, tags, writeBytes, partOf(job, partForSound, 1));
    };
    auto end = saver.save({.target = path,
                           .mayReplace = {.agreed = agreed},
                           .write = writeFile,
                           .expectedBytes = fileBytes,
                           .shouldCancel = job.shouldCancel});
    if (end.trouble == SaveTrouble::driveIsFull)
        end.error = notEnoughSpace(target, fileBytes).error;
    if (end.saved)
        exportedLoudness = measuredLoudness;
    return end;
}

Status SoundExport::write(RenderedSong& sound, const ExportChoices& choices, const SongTags& tags,
                          const WriteBytes& writeBytes, const JobControl& job) const
{
    if (choices.format == ExportFormat::wav)
        return writeWav(sound, choices.wavQuality, tags, writeBytes, job);
    const auto encoder = makeEncoder(kilobitsPerSecond(choices.mp3Quality));
    if (!encoder)
        return encoder.error();
    return writeMp3(sound, *encoder.value(), tags, writeBytes, job);
}

} // namespace iconsequence
