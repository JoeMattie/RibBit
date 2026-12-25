#pragma once

#include "AppFolders.h"
#include "songfile/storage/Disk.h"

#include <filesystem>
#include <set>

namespace iconsequence {

// Notes in which home folder songs or sounds were saved. The next copy of the app looks where that was last, to bring
// the songs over. Use it on one thread at a time, and not on the screen's.
//
// Each function says whether everything is noted.
class SavedPlaces {
public:
    SavedPlaces(Disk&, AppFolders);

    bool saved(const std::filesystem::path& file);
    bool tryNow();
    // Call it again and again until everything is noted. After each failure it waits for twice as many calls, because a
    // drive that does not answer can take a minute each time.
    bool tryWhenDue();

private:
    bool note(const std::filesystem::path& file) const;

    Disk& disk;
    const AppFolders folders;
    std::set<std::filesystem::path> notNoted; // Files. Two in the same folder can be links to different places.
    int callsBetween = 1;
    int callsToGo = 0;
};

} // namespace iconsequence
