#pragma once

#include "songfile/storage/Disk.h"

#include <filesystem>
#include <optional>

namespace iconsequence {

// Why the home folder is the one in Documents and not the one of the app. The first that is true counts.
enum class WhyDocuments {
    notOnWindows,
    insideZip,       // The app was started from the folder for temporary files, which does not last.
    withoutItsFiles, // Only the program was taken out of its zip.
    pathTooLong,     // It leaves no room for the names of songs.
    cannotWrite      // Such as in Program Files.
};

// The folder that has the person's Songs, Exports and Sounds in it: the one of RibBit.exe, or RibBit in Documents.
struct HomeFolder {
    std::filesystem::path folder;             // Need not be there yet.
    std::optional<WhyDocuments> whyDocuments; // Empty when it is the folder of the app.

    // Tries to write there, so ask once at the start and not on every use.
    static HomeFolder ofThisApp();
    static std::filesystem::path inDocuments();
};

struct PlaceOfApp {
    bool isOnWindows = false;
    std::filesystem::path app;       // The folder of the program.
    std::filesystem::path temporary; // Where the system wants temporary files. Unpackers use it, too.
    std::filesystem::path documents; // The home folder there.
};

HomeFolder homeFolderFor(Disk& disk, const PlaceOfApp& place);

} // namespace iconsequence
