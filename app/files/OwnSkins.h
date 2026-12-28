#pragma once

#include "../look/OwnSkin.h"
#include "AppFolders.h"
#include "BackgroundWork.h"
#include "ExportSaver.h"

namespace iconsequence {

// The skins that somebody has made, each in a file of its own in the folder Skins.
//
// The app never reads them at its start, so it opens whatever is in them: the settings hold the chosen one. All file
// work runs on another thread.
class OwnSkins final {
public:
    OwnSkins(const AppFolders&, Ask, Disk& = realDisk());

    struct Kept {
        // Its name here is that of no other skin. Of two with the same name, the second one gets a number.
        look::OwnSkin skin;
        ReadReport report;
        std::filesystem::path file;
        Checksum content; // When something else is in the file later, it is not ours to replace or delete.
    };

    // Reads the folder again. Somebody can put a file there at any time.
    void lookAgain()
    {
        lookAgain([] {});
    }
    juce::ChangeBroadcaster changes; // Tells about a new list, a moment later.

    const std::vector<Kept>& all() const { return found.skins; }
    // These stay as they are.
    struct NotOpened {
        juce::String file, reason;
    };
    const std::vector<NotOpened>& notOpened() const { return found.notOpened; }

    const Kept* find(const juce::String& name) const; // Null when there is none. Good until the list changes.
    bool isTaken(const juce::String& name) const;     // By one of these or one of the app.
    bool isSaved(const look::OwnSkin&) const;         // With this name and all of these values.
    bool wouldReplace(const juce::String& name) const; // Whether saving a skin with this name replaces a file.
    // Whether somebody would lose changes when the app gets another skin and forgets this one.
    bool wouldLose(const look::OwnSkin&) const;

    // Replaces the file of the skin with this name, so the person has to agree before. Without one, it makes a new
    // file.
    //
    // A file from a newer version, one with mistakes in it, and one that has changed since the app read it stay as they
    // are. Then the skin gets a new file and a new name, and the person hears of it. They also hear when it could not
    // be saved. `then` is called with the skin under its name only when it was.
    void save(const look::OwnSkin&, std::function<void(const look::OwnSkin&)> then);

    // For these two, `then` is called when it is done, and at once for a skin that has no file. The person hears when
    // it did not work.
    //
    // The file with the new name is there before the old one goes. An old one that save() would not replace stays.
    void rename(const juce::String& name, const juce::String& newName, std::function<void()> then);
    void remove(const juce::String& name, std::function<void()> then); // The person has to agree before.

    // Copies a skin file from anywhere into the folder as it is, unless it is there already, and calls `then` with the
    // skin. The person hears when it cannot be opened or copied.
    void bring(const juce::File&, std::function<void(const look::OwnSkin&)> then);

    // Whether it still reads or saves.
    bool isWorking() const { return background.isRunning() || saver.isWorking(); }

private:
    struct Found {
        std::vector<Kept> skins;
        std::vector<NotOpened> notOpened;
    };
    static Found read(Disk&, const std::vector<std::filesystem::path>& folders);
    void lookAgain(std::function<void()> then);
    void wasSaved(Kept);

    const Ask ask;
    Disk& disk;
    const std::vector<std::filesystem::path> folders; // New ones go into the last.
    Found found;
    ExportSaver saver;
    BackgroundWork background; // Goes first, after it has finished everything. Then the saver does the same.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OwnSkins)
};

} // namespace iconsequence
