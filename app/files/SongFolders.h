#pragma once

#include "AppFolders.h"
#include "BackgroundWork.h"
#include "songfile/storage/Disk.h"

#include <filesystem>
#include <functional>
#include <vector>

namespace iconsequence {

// The folders besides Songs in which somebody has saved or opened a song, for the list of songs.
//
// They are noted for the next start, in the same private file as the home folders. One inside the home folder counts
// from there. So it is still right when the home folder was moved, and in the next copy of the app. One in the home
// folder of another copy counts only for the copy that used it, because the list leaves out what an old copy has. This
// does not say that a home folder is in use. SavedPlaces does that.
//
// Use it on the screen's thread. It asks the disk on a thread of its own, and deleting it finishes that.
class SongFolders {
public:
    SongFolders(Disk&, const AppFolders&);

    std::function<void()> changed = [] {};

    // After a song was saved or opened. Its folder is among them at once, whether that can be noted or not.
    void used(const juce::File& song);
    // Other copies of the app may have noted some, and songs may have come from them.
    void lookAgain();

    // The one that was used last comes first. Those that were only noted beside the songs are at the end.
    const std::vector<std::filesystem::path>& newestFirst() const { return all; }
    static constexpr std::size_t most = 50; // Each one is a folder that the list reads every time.

    // For tests, which have to wait for it.
    bool isWorking() const { return background.isRunning(); }

private:
    using Paths = std::vector<std::filesystem::path>;

    // Not on the account of an administrator that somebody has only borrowed for this start. The private file there is
    // of that person.
    bool mayUseList() const { return folders.usedHomes != juce::File{} && !folders.found.isOnOtherAccount; }
    void noteThem();
    void putTogether();

    Disk& disk;
    const AppFolders folders;
    Paths usedNow; // The last one comes first, as in the others.
    Paths noted;
    Paths besideSongs;
    Paths all;
    Paths notNoted; // The last one is at the end.
    bool isLooking = false;
    bool mustLookAgain = false;
    BackgroundWork background; // Goes first, after it has finished everything.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongFolders)
};

} // namespace iconsequence
