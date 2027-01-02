#pragma once

#include "../synth/OwnPresets.h"
#include "AppFolders.h"
#include "BackgroundWork.h"
#include "OtherFiles.h"
#include "Question.h"
#include "songfile/storage/OwnSounds.h"

#include <filesystem>
#include <map>
#include <memory>
#include <set>

namespace iconsequence {

// Where the files of one list are.
struct OwnPlace {
    juce::File folder;
    juce::File inDocuments; // The same folder in AppFolders::homeInDocuments.
    // For FileSaver, and for this list alone. The first one that looks there at the start goes on with the saves that a
    // crash has cut short, and a list has to know which of its files still wait for that.
    juce::File saves;
    int levelsBelowHome = 1;
    juce::String settings = {}; // Ends the names of the settings that are only about these files.
    juce::String inChosen = {}; // The folder for them in the one that the person chooses. Empty for that one itself.
};
OwnPlace placeOf(const AppFolders&, const RulesFor<Instrument>&);
OwnPlace placeOf(const AppFolders&, const RulesFor<NamedEffect>&);

// The person's own sounds, each in a file of its own in the Sounds folder. A folder in there is a folder of the list.
//
// It keeps presets for effects in the same way, see OwnPresetsOf. Each kind of effect has a list and a folder of its
// own.
//
// The person can choose another folder for new sounds in Settings. The list then has the sounds of both.
//
// A change shows in the list at once. The files follow, one after the other, on a thread of their own. The person
// hears about every file that could not be written or deleted, and the list then shows what is really kept.
template <typename Content>
class OwnPresetsOnDiskOf final : public OwnPresetsOf<Content>, public OtherFiles, private juce::Timer {
public:
    using OwnPreset = OwnPresetOf<Content>;
    using Rules = RulesFor<Content>;

    OwnPresetsOnDiskOf(const AppFolders&, Rules, juce::PropertySet&, Ask, Disk& = realDisk());
    ~OwnPresetsOnDiskOf() override;
    using OwnPresetsOf<Content>::changes;

    const std::vector<OwnPreset>& all() const override { return list.all(); }
    std::vector<std::string> folders() const override { return isRead ? list.folders() : std::vector<std::string>{}; }
    // These are refused until the list has been read, which takes a moment after the start.
    Status makeFolder(const std::string& name) override;
    Status renameFolder(const std::string& folder, const std::string& newName) override;
    Status removeFolder(const std::string& folder) override;
    Status save(OwnPreset) override;
    Status replace(OwnPresetNumber, OwnPreset) override;
    void saveOver(OwnPresetNumber, OwnPreset, std::function<void(const SavedOver&)> then) override;
    void whenSaved(OwnPresetNumber, std::function<void(const OwnPresetId&)> then) override;
    Status rename(const OwnPresetId&, const std::string& newName) override;
    Status remove(const OwnPresetId&) override;
    Status move(OwnPresetNumber, const OwnPresetId& to) override;
    Status mayTake(const OwnPresetId&, OwnPresetNumber) override;
    bool areKeptForNextTime() const override { return true; }

    // Sounds that could not be written are gone when the app closes, so this asks about them.
    void finish(std::function<void(bool mayClose)> then) override;
    bool areFinished() const override;
    void lookForNew() override;
    void refreshFromDisk() override;
    void newFilesGoTo(const juce::File& chosen) override;

    // Called once at the start, when nobody can read the folder. It asks as for everything else. Lists that are in one
    // folder can say it only once.
    std::function<void(const Error&)> isNotReadable = [this](const Error& error) { sayItIsNotReadable(error); };
    void sayItIsNotReadable(const Error&) const;

    // For tests, which have to wait for it, but not for the timer.
    bool isWorking() const { return background.isRunning(); }
    void tryAgainNow() { timerCallback(); }

private:
    using OwnSound = OwnFileOf<Content>;
    using SavedSound = SavedFileOf<Content>;
    static constexpr OwnWords words = ownWords<Content>;

    class Files;
    struct Unreadable;
    struct Opened;
    struct Found;
    struct Saved;
    struct MovedOnDisk;
    struct RenamedFolder;
    struct SavedIfKnown;
    struct LookedAgain;
    struct NewOnDisk;
    struct KnownSound;

    // Of a folder that somebody renames or deletes. The person hears about all of them at once.
    struct Staying {
        juce::StringArray sounds;
        std::optional<Error> why;
        Status mayGo = Done{}; // Only for the thread of the files.
    };
    using Together = std::shared_ptr<Staying>;

    void show(const Found&);
    void rememberCustom1();
    template <typename Work, typename Then>
    void changeFiles(OwnPresetNumber, Work, Then);
    void write(const OwnPreset&);
    Status makeFolder(const std::string& name, const std::optional<std::string>& oldName);
    Status move(OwnPresetNumber, const OwnPresetId& to, const Together&);
    Status remove(const OwnPresetId&, const Together&);
    Status moveAll(const std::string& folder, const std::string& newName);
    void removeEmptyFolder(const std::string& folder, const Together&);
    void showWritten(const OwnPreset&, const Saved&);
    void takeBack(const OwnPreset& before);
    void rememberEnd(OwnPresetNumber, const SaveEnd&);
    bool isNotSaved(OwnPresetNumber) const;
    void renameFile(const OwnPresetId&, const OwnPreset& renamed);
    OwnPresetNumber numberForLateRename(const OwnPreset& renamed);
    std::vector<OwnPreset> onlyInList() const;
    void tell(const std::vector<SaveEnd>& news);
    void showAs(OwnPresetNumber, const OwnPresetId& onDisk);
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
    const juce::String endOfSettings; // See OwnPlace.
    const Ask ask;
    OwnPresetsInMemoryOf<Content> list;
    std::vector<NotSaved> notSaved;
    std::map<std::filesystem::path, LateRename> lateRenames; // By the note of a save that can still end well.
    std::vector<OwnPreset> agreedToLose;                     // Since the last finish().
    std::multiset<OwnPresetNumber> changesRunning;           // Of these sounds.
    std::set<OwnPresetNumber> firstSaveWaiting;              // Until the look before their first save has answered.
    std::map<OwnPresetNumber, std::vector<std::function<void()>>> heldChanges; // Later ones for such a sound.
    std::multimap<OwnPresetNumber, OwnPresetId> oldNames;    // That these sounds have until their changes have ended.
    bool isFinishing = false;
    bool isRead = false;
    bool refreshing = false;
    bool refreshAgain = false;
    std::unique_ptr<Files> files; // Used on the thread of `background` only.
    const std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    BackgroundWork background;    // Goes first, after it has finished everything.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OwnPresetsOnDiskOf)
};
using OwnPresetsOnDisk = OwnPresetsOnDiskOf<Instrument>;
extern template class OwnPresetsOnDiskOf<Instrument>;
extern template class OwnPresetsOnDiskOf<NamedEffect>;

} // namespace iconsequence
