#pragma once

#include "BackgroundWork.h"
#include "Question.h"
#include "songfile/storage/FileSaver.h"

namespace iconsequence {

// Saves exports, one after the other, with a thread and a FileSaver of its own. So saving and the recovery copies go on
// meanwhile. It also tells the person about files that an export leaves behind. It never writes into a file that a link
// leads to. Own skins are saved with it too.
class ExportSaver final : private juce::Timer {
public:
    // The folder is the app's private one for saves. Nothing is read or written before the first export. The home
    // folder is as for a FileSaver.
    ExportSaver(const juce::File& privateFolder, Disk&, Ask, const juce::File& home = {});

    // The work runs on that thread.
    void save(const juce::File& target, std::function<SaveEnd(FileSaver&)> work,
              std::function<void(const SaveEnd&)> then);

    // For tests, which have to wait for it.
    bool isWorking() const { return background.isRunning(); }

private:
    void tell(const std::vector<SaveEnd>& news);
    void tellAboutFilesOf(const SaveEnd&);
    void timerCallback() override;

    const Ask ask;
    Disk& disk;
    FileSaver saver;           // Used on the thread of `background` only.
    BackgroundWork background; // Goes first, after it has finished everything.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ExportSaver)
};

// For work that ends before there is anything to save.
SaveEnd noFile(const juce::File& target, const SaveProblem&);

// These two are work for an ExportSaver. The second one saves a picture as a PNG file.
SaveEnd saveBytes(FileSaver&, std::span<const std::byte>, const juce::File& target, const Agreed&);
SaveEnd savePng(FileSaver&, const juce::Image&, const juce::File& target, const Agreed&);

} // namespace iconsequence
