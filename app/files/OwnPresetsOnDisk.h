#pragma once

#include "../synth/OwnPresets.h"
#include "AppFolders.h"
#include "BackgroundWork.h"
#include "Question.h"
#include "songfile/storage/OwnSounds.h"

#include <filesystem>
#include <set>

namespace iconsequence {

// The person's own sounds, each in a file of its own in the Sounds folder. A folder in there is a folder of the list.
//
// A change shows in the list at once. The files follow, one after the other, on a thread of their own. The person
// hears about every file that could not be written or deleted, and the list then shows what is really kept.
class OwnPresetsOnDisk final : public OwnPresets, private juce::Timer {
public:
    // Asks the person something. There is one thing to do for each answer, or none.
    using Ask = std::function<void(Question, std::vector<std::function<void()>>)>;

    OwnPresetsOnDisk(const AppFolders&, SoundRules, juce::PropertySet&, Ask, Disk& = realDisk());
    ~OwnPresetsOnDisk() override;

    const std::vector<OwnPreset>& all() const override { return list.all(); }
    // These are refused until the list has been read, which takes a moment after the start.
    Status save(OwnPreset) override;
    Status rename(const OwnPresetId&, const std::string& newName) override;
    Status remove(const OwnPresetId&) override;
    bool areKeptForNextTime() const override { return true; }

    // For tests, which have to wait for it.
    bool isWorking() const { return background.isRunning(); }

private:
    class Files;
    struct Found;
    struct Saved;

    void show(const Found&);
    void tell(const std::vector<SaveEnd>& news);
    void tellAboutFilesOf(const SaveEnd&);
    void tellAboutUnreadable(const std::vector<SoundThatDidNotOpen>&);
    const OwnPreset* find(const OwnPresetId&) const;
    void timerCallback() override;

    juce::PropertySet& settings;
    const Ask ask;
    OwnPresetsInMemory list;
    std::set<std::filesystem::path> stillTried; // The notes of saves that the person knows are not finished.
    bool isRead = false;
    std::unique_ptr<Files> files; // Used on the thread of `background` only.
    BackgroundWork background;    // Goes first, after it has finished everything.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OwnPresetsOnDisk)
};

} // namespace iconsequence
