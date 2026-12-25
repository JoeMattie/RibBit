#pragma once

#include "BackgroundWork.h"
#include "ExportChoices.h"
#include "Question.h"
#include "songfile/storage/FileSaver.h"

#include <atomic>

namespace iconsequence {

// Makes the encoder for an MP3 file with this many kilobits a second. Tests put another one in its place.
using Mp3EncoderMaker = std::function<Result<std::unique_ptr<Mp3Encoder>>(int)>;

// Makes a WAV or an MP3 file of a song, one at a time.
//
// It has a thread and a FileSaver of its own, so saving and the recovery copies go on during a long export. Deleting
// it cancels the export that is running.
class SoundExport final : private juce::Timer {
public:
    // The folder is the app's private one for saves. Nothing is read or written before the first export.
    explicit SoundExport(const juce::File& privateFolder, Disk& = realDisk(), Mp3EncoderMaker = makeMp3Encoder);
    ~SoundExport() override;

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

    // For tests, which have to wait for it.
    bool isWorking() const { return background.isRunning(); }

private:
    // An Error means that there is no file, whatever the place: the person has cancelled, or nothing can be heard.
    Result<SaveEnd> makeFile(const Song&, const ExportChoices&, const juce::File& target, const Agreed&);
    Status write(RenderedSong&, const ExportChoices&, const SongTags&, const WriteBytes&, const JobControl&) const;
    void tell(const std::vector<SaveEnd>& news);
    void tellAboutFilesOf(const SaveEnd&);
    void timerCallback() override;

    bool running = false;
    juce::String name, leftOutText;
    std::atomic<double> fraction = 0;
    std::atomic<bool> shouldCancel = false;

    Disk& disk;
    const Mp3EncoderMaker makeEncoder;
    FileSaver saver;           // Used on the thread of `background` only.
    BackgroundWork background; // Goes first, after it has finished everything.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundExport)
};

} // namespace iconsequence
