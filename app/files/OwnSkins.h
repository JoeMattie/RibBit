#pragma once

#include "../look/OwnSkin.h"
#include "AppFolders.h"
#include "BackgroundWork.h"

namespace iconsequence {

// The skins that somebody has made, each in a file of its own in the folder Skins.
//
// The app never reads them at its start, so it opens whatever is in them: the settings hold the chosen one. All file
// work runs on another thread.
class OwnSkins final {
public:
    explicit OwnSkins(const AppFolders&, Disk& = realDisk());

    struct Kept {
        // Its name here is that of no other skin. Of two with the same name, the second one gets a number.
        look::OwnSkin skin;
        ReadReport report;
        std::filesystem::path file;
        Checksum content; // When something else is in the file later, it is not ours to replace or delete.
    };

    // Reads the folder again. Somebody can put a file there at any time.
    void lookAgain();
    juce::ChangeBroadcaster changes; // Tells about a new list, a moment later.

    const std::vector<Kept>& all() const { return found.skins; }
    // These stay as they are.
    struct NotOpened {
        juce::String file, reason;
    };
    const std::vector<NotOpened>& notOpened() const { return found.notOpened; }

    // For tests, which have to wait for it.
    bool isWorking() const { return background.isRunning(); }

private:
    struct Found {
        std::vector<Kept> skins;
        std::vector<NotOpened> notOpened;
    };
    static Found read(Disk&, const std::vector<std::filesystem::path>& folders);

    Disk& disk;
    const std::vector<std::filesystem::path> folders; // New ones go into the last.
    Found found;
    BackgroundWork background; // Goes first, after it has finished everything.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OwnSkins)
};

} // namespace iconsequence
