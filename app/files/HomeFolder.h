#pragma once

#include "songfile/storage/Disk.h"

#include <chrono>
#include <filesystem>
#include <functional>
#include <optional>

namespace iconsequence {

// Why the home folder is the one in Documents and not the one of the app. The first that is true counts.
enum class WhyDocuments {
    notOnWindows,
    insideZip,       // The app was started from the folder for temporary files, which does not last.
    maybeInsideZip,  // The system does not tell where that folder is.
    withoutItsFiles, // Only the program was taken out of its zip.
    pathTooLong,     // It leaves no room for the names of songs.
    cannotWrite      // Such as in Program Files.
};

// The folder that has the person's Songs, Exports and Sounds in it: the one of RibBit.exe, or RibBit in Documents.
struct HomeFolder {
    std::filesystem::path folder;             // Need not be there yet.
    std::optional<WhyDocuments> whyDocuments; // Empty when it is the folder of the app.
    bool canWrite = true;                     // Else songs are beside the app, but it takes no new files.

    // Tries to write there, for up to a second, so ask once at the start and not on every use.
    static HomeFolder ofThisApp();
    static std::filesystem::path inDocuments();
};

struct PlaceOfApp {
    bool isOnWindows = false;
    std::filesystem::path app;       // The folder of the program.
    std::filesystem::path temporary; // Where the system wants temporary files. Unpackers use it, too.
    std::filesystem::path documents; // The home folder there.

    static PlaceOfApp ofThisApp();
};

// Tests pass a way to wait that takes no time.
HomeFolder homeFolderFor(Disk& disk, const PlaceOfApp& place,
                         const std::function<void(std::chrono::milliseconds)>& wait = {});

} // namespace iconsequence
