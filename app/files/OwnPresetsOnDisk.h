#pragma once

#include "../synth/OwnPresets.h"
#include "AppFolders.h"
#include "BackgroundWork.h"
#include "OtherFiles.h"
#include "Question.h"
#include "songfile/storage/OwnSounds.h"

#include <filesystem>
#include <map>
#include <set>

namespace iconsequence {

// The person's own sounds, each in a file of its own in the Sounds folder. A folder in there is a folder of the list.
//
// The person can choose another folder for new sounds in Settings. The list then has the sounds of both.
//
// A change shows in the list at once. The files follow, one after the other, on a thread of their own. The person
// hears about every file that could not be written or deleted, and the list then shows what is really kept.
class OwnPresetsOnDisk final : public OwnPresets, public OtherFiles, private juce::Timer {
public:
    OwnPresetsOnDisk(const AppFolders&, SoundRules, juce::PropertySet&, Ask, Disk& = realDisk());
    ~OwnPresetsOnDisk() override;

    const std::vector<OwnPreset>& all() const override { return list.all(); }
    std::vector<std::string> folders() const override { return list.folders(); }
    // These are refused until the list has been read, which takes a moment after the start.
    Status makeFolder(const std::string& name) override;
    Status save(OwnPreset) override;
    Status replace(OwnPresetNumber, OwnPreset) override;
    void saveOver(OwnPresetNumber, OwnPreset, std::function<void(const SavedOver&)> then) override;
    void whenSaved(OwnPresetNumber, std::function<void(const OwnPresetId&)> then) override;
    Status rename(const OwnPresetId&, const std::string& newName) override;
    Status remove(const OwnPresetId&) override;
    Status mayTake(const OwnPresetId&, OwnPresetNumber) override;
    bool areKeptForNextTime() const override { return true; }

    // Sounds that could not be written are gone when the app closes, so this asks about them.
    void finish(std::function<void(bool mayClose)> then) override;
    bool areFinished() const override;
    void lookForNew() override;
    void newFilesGoTo(const juce::File& chosen) override;

    // For tests, which have to wait for it, but not for the timer.
    bool isWorking() const { return background.isRunning(); }
    void tryAgainNow() { timerCallback(); }

private:
    class Files;
    struct Unreadable;
    struct Opened;
    struct Found;
    struct Saved;
    struct SavedIfKnown;
    struct LookedAgain;
    struct NewOnDisk;
    struct KnownSound;

    void show(const Found&);
    template <typename Work, typename Then>
    void changeFiles(OwnPresetNumber, Work, Then);
    void write(const OwnPreset&);
    void showWritten(const OwnPreset&, const Saved&);
    void takeBack(const OwnPreset& before);
    void rememberEnd(OwnPresetNumber, const SaveEnd&);
    bool isNotSaved(OwnPresetNumber) const;
    OwnPresetNumber numberForLateRename(const OwnPreset& renamed);
    std::vector<OwnPreset> onlyInList() const;
    void tell(const std::vector<SaveEnd>& news);
    void showName(OwnPresetNumber, const std::string& onDisk);
    void showLateRename(const SaveEnd&);
    void lookAfterLateRename(OwnPresetNumber lateOne);
    void tellAboutFilesOf(const SaveEnd&);
    juce::StringArray toldSoFar(const Opened&, const juce::String& setting) const;
    void tellAboutUnreadable(const Opened&, const juce::String& setting);
    void addToList(const NewOnDisk&);
    void timerCallback() override;

    // A sound whose last save did not end well, or not yet.
    struct NotSaved {
        OwnPresetNumber sound;
        SaveEnd end;
    };

    struct LateRename {
        OwnPreset renamed;
        OwnPresetNumber from; // The same number when the sound stays in its file.
    };

    juce::PropertySet& settings;
    const Ask ask;
    OwnPresetsInMemory list;
    std::vector<NotSaved> notSaved;
    std::map<std::filesystem::path, LateRename> lateRenames; // By the note of a save that can still end well.
    std::vector<OwnPreset> agreedToLose;                     // Since the last finish().
    std::multiset<OwnPresetNumber> changesRunning;           // Of these sounds.
    std::multimap<OwnPresetNumber, OwnPresetId> oldNames;    // That these sounds have until their changes have ended.
    bool isFinishing = false;
    bool isRead = false;
    std::unique_ptr<Files> files; // Used on the thread of `background` only.
    BackgroundWork background;    // Goes first, after it has finished everything.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OwnPresetsOnDisk)
};

} // namespace iconsequence
