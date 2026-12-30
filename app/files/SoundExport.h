#pragma once

#include "ExportChoices.h"
#include "ExportSaver.h"
#include "SongCover.h"
#include "synth/mix/LufsMeter.h"

#include <atomic>
#include <optional>

namespace iconsequence {

// Makes the encoder for an MP3 file with this many kilobits a second. Tests put another one in its place.
using Mp3EncoderMaker = std::function<Result<std::unique_ptr<Mp3Encoder>>(int)>;
// Makes the cover of an MP3 file, which is a JPEG file. Tests put another one in its place.
using CoverMaker = std::function<std::vector<std::byte>(const Song&, const songs::DigitShapes&, const look::Palette&)>;

// Makes a WAV or an MP3 file of a song, one at a time. Deleting it cancels the export that is running.
class SoundExport final {
public:
    // The folder is the app's private one for saves. Nothing is read or written before the first export.
    explicit SoundExport(const juce::File& privateFolder, Disk& = realDisk(), Mp3EncoderMaker = makeMp3Encoder,
                         CoverMaker = songCover);
    ~SoundExport();

    // For what the person has to hear about files that an export leaves behind. Set it before the first one.
    Ask ask;

    // Call it only while none is running. An older file with this name stays whole until the new one is finished, and
    // it is replaced only if its content is the one that the person agreed to.
    void start(SongState, const ExportChoices&, const juce::File& target, const Agreed&,
               std::function<void(const SaveEnd&)> then);
    // Asks it to stop, which takes a moment. Once the file has its name, it stays.
    void cancel() { shouldCancel = true; }

    // Empty when this computer can make MP3 files. Otherwise it says what to do.
    std::optional<Error> whyNoMp3() const;

    bool isRunning() const { return running; }
    double fractionDone() const { return fraction; }
    juce::String fileName() const { return name; }
    // Which tracks with notes are not in this file, or in the last one. Empty when all of them are.
    juce::String leftOut() const { return leftOutText; }
    // Whole-song BS.1770-4 integrated LUFS and sample peak dBFS of the last completed export.
    std::optional<ExportLoudness> loudness() const { return exportedLoudness; }

    // For tests, which have to wait for it.
    bool isWorking() const { return exports.isWorking(); }

private:
    using DrawCover = std::function<std::vector<std::byte>(const Song&)>;
    // Without `drawCover`, the file gets no cover.
    SaveEnd makeFile(FileSaver&, const Song&, const DrawCover& drawCover, const ExportChoices&,
                     const juce::File& target, const Agreed&);
    DrawCover coverMaker() const;
    Status write(RenderedSong&, const ExportChoices&, const SongTags&, const WriteBytes&, const JobControl&) const;

    bool running = false;
    juce::String name, leftOutText;
    std::optional<ExportLoudness> exportedLoudness;
    std::atomic<double> fraction = 0;
    std::atomic<bool> shouldCancel = false;

    Disk& disk;
    const Mp3EncoderMaker makeEncoder;
    const CoverMaker makeCover;
    ExportSaver exports; // Goes first, after it has finished everything.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundExport)
};

} // namespace iconsequence
