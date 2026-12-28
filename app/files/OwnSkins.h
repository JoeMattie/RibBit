#pragma once

#include "../look/Skins.h"
#include "AppFolders.h"
#include "BackgroundWork.h"
#include "ExportSaver.h"

namespace iconsequence {

// The skins that somebody has made, each in a file of its own in the folder Skins.
//
// On Windows, new ones go into the one in Documents, so that every release finds them and none goes with an old one.
// The app also reads the one beside itself, where they can be on a USB stick.
//
// The app never reads them at its start, so it opens whatever is in them: the settings hold the chosen one, and which
// file it has. When a save or a new name changes that, it goes into the settings too. All file work runs on another
// thread.
class OwnSkins final {
public:
    OwnSkins(const AppFolders&, juce::PropertySet& settings, Ask, Disk& = realDisk());

    struct Kept {
        // Its name here is that of no other skin. Of two with the same name, the second one gets a number, which stays
        // with its file until the app closes. The chosen one always keeps its name.
        look::OwnSkin skin;
        ReadReport report;
        std::filesystem::path file;
        Checksum content; // When something else is in the file later, it is not ours to replace or delete.
        std::filesystem::path alsoIn = {}; // Another folder that has the same file. This one stands for both.

        look::OwnSkinWithFile withFile() const;
        bool isIn(const look::FileOfSkin&) const;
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

    // These two are null when there is none. Good until the list changes.
    const Kept* find(const std::optional<look::FileOfSkin>&) const; // Null too when something else is in it now.
    const Kept* find(const std::filesystem::path& file) const;      // Whatever is in it.
    bool isTaken(const juce::String& name) const;                   // By one of these or one of the app.
    bool isSaved(const look::OwnSkinWithFile&) const;               // With this name and all of these values.
    bool wouldReplace(const look::OwnSkinWithFile&) const;          // Whether saving it replaces its file.
    // Whether somebody would lose changes when the app gets another skin and forgets this one.
    bool wouldLose(const look::OwnSkin&) const;

    // These three work on the file of the skin or on none, whatever name another one has.

    // Replaces the file of the skin, so the person has to agree before. Without one, it makes a new file, and when
    // another skin has the name already, this one gets a new name.
    //
    // A file from a newer version, one with mistakes in it, and one that has changed since the app read it stay as they
    // are. Then the skin gets a new file, also when its own is gone. The person hears of that and of a new name, and
    // when it could not be saved. `then` is called with the skin as it is in its file only when it was.
    void save(const look::OwnSkinWithFile&, std::function<void(const look::OwnSkinWithFile&)> then);

    // For these two, `then` is called when it is done, also for a skin that has no file or whose file is gone. The
    // person hears when it did not work.
    //
    // The file with the new name is there before the old one goes. An old one that save() would not replace stays.
    // The same file in another folder stays too, with a card of its own from then on, and the person hears of it.
    void rename(const look::OwnSkinWithFile&, const juce::String& newName,
                std::function<void(const look::OwnSkinWithFile&)> then);
    void remove(const look::OwnSkinWithFile&, std::function<void()> then); // The person has to agree before.

    // Copies a skin file from anywhere into the folder as it is, unless it is there already, and calls `then` with the
    // one in the folder. By then, the list is as the folder is. The person hears when it cannot be opened or copied.
    void bring(const juce::File&, std::function<void(const std::filesystem::path&)> then);

    // Whether it still reads or saves.
    bool isWorking() const { return background.isRunning() || saver.isWorking(); }

private:
    struct Found {
        std::vector<Kept> skins;
        std::vector<NotOpened> notOpened;
    };
    struct Named {
        look::FileOfSkin file;
        juce::String name;
    };
    static Found read(Disk&, const std::vector<std::filesystem::path>& folders, const std::vector<Named>&);
    static void giveNames(std::vector<Kept>&, const std::vector<Named>&);
    std::vector<Named> namesSoFar() const;
    void lookAgain(std::function<void()> then);
    void wasSaved(Kept);
    void isNow(const look::OwnSkinWithFile& before, const look::OwnSkinWithFile& now);
    void isGone(const look::FileOfSkin&);

    juce::PropertySet& settings;
    const Ask ask;
    Disk& disk;
    const std::vector<std::filesystem::path> folders; // New ones go into the first.
    Found found;
    ExportSaver saver;
    BackgroundWork background; // Goes first, after it has finished everything. Then the saver does the same.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OwnSkins)
};

} // namespace iconsequence
