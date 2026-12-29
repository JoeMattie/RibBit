#pragma once

#include "AppFolders.h"
#include "songfile/storage/Disk.h"

#include <chrono>
#include <filesystem>
#include <vector>

namespace iconsequence {

// Notes in which home folder songs, sounds or presets were saved. The next copy of the app looks where that was last,
// to bring the songs over. Use it on one thread at a time, and not on the screen's.
//
// Each function says whether everything is noted.
class SavedPlaces {
public:
    // After a failure that took longer than longTry, the others have to wait for the next try.
    SavedPlaces(Disk&, AppFolders, std::chrono::milliseconds longTry = std::chrono::seconds{1});

    bool saved(const std::filesystem::path& file);
    // The last time before the app closes. So each file gets a try of its own.
    bool tryNow() { return tryThem(false); }
    // Call it again and again until everything is noted. After each failure it waits for twice as many calls, because a
    // drive that does not answer can take a minute each time.
    bool tryWhenDue();

private:
    bool tryThem(bool onlyOnePerFolder); // Of those that fail.
    bool note(const std::filesystem::path& file) const;

    Disk& disk;
    const AppFolders folders;
    const std::chrono::milliseconds longTry;
    // Files, because two in the same folder can be links to different places. Those that failed last are at the end.
    std::vector<std::filesystem::path> notNoted;
    int callsBetween = 1;
    int callsToGo = 0;
};

} // namespace iconsequence
