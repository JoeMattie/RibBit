#pragma once

#include "songfile/storage/Disk.h"

#include <chrono>
#include <filesystem>
#include <functional>
#include <optional>
#include <thread>
#include <vector>

namespace iconsequence {

// Why the home folder is the one in Documents and not the one of the app. The first that is true counts.
enum class WhyDocuments {
    notOnWindows,
    insideZip,       // The app was started from the folder for temporary files, which does not last.
    maybeInsideZip,  // The system does not tell where that folder is.
    withoutItsFiles, // Only the program was taken out of its zip.
    amongPrograms,   // In a folder where usually only an administrator can write, such as Program Files.
    pathTooLong,     // It leaves no room for the names of songs.
    asAdministrator, // This start can write where the next usual one perhaps cannot.
    cannotWrite
};

// The folder that has the person's Songs, Exports and Sounds in it: the one of RibBit.exe, or RibBit in Documents.
struct HomeFolder {
    std::filesystem::path folder;             // Need not be there yet.
    std::optional<WhyDocuments> whyDocuments; // Empty when it is the folder of the app.
    bool canWrite = true;                     // Else songs are beside the app, but it takes no new files.
    bool leavesSongs = false;     // Songs or sounds lie beside an app inside a zip, and it does not show them.
    bool isOfOtherPerson = false; // These Documents are of the administrator whose password was typed. Usual starts
                                  // do not find what is saved there.

    // Tries to write there. That can take a second, or longer on a drive that answers slowly. So ask once at the start
    // and not on every use.
    static HomeFolder ofThisApp();
    static std::filesystem::path inDocuments();
};

// The rights that Windows gave this program. Most administrators have two sets. Their programs get the smaller one, and
// the raised one only after "Run as administrator". Everybody else has one set, and so has an administrator without
// User Account Control.
enum class Rights { unknown, onlyOneSet, smaller, raised };
// These three are only for Windows.
Rights rightsOfThisApp();
// Whether the person whose desktop this is has started the app. Empty when Windows does not tell.
std::optional<bool> isAccountOfSession();
// After "Run as administrator" with the password of somebody else. The app is theirs then, with their Documents.
bool isRunByOtherAdministrator();

struct PlaceOfApp {
    bool isOnWindows = false;
    std::filesystem::path app;                   // The folder of the program.
    std::filesystem::path temporary;             // Where the system wants temporary files. Unpackers use it, too.
    std::vector<std::filesystem::path> programs; // Where the system wants programs.
    std::filesystem::path documents;             // The home folder there.
    Rights rights = Rights::unknown;             // Counts as a usual start, and so do all but the raised ones.
    bool isOtherAdministrator = false;           // Than the person whose desktop this is.

    static PlaceOfApp ofThisApp(); // Only Windows gets all of it.
};

// Tests pass one of their own.
struct Clock {
    std::function<std::chrono::steady_clock::time_point()> now = std::chrono::steady_clock::now;
    std::function<void(std::chrono::milliseconds)> wait = [](auto time) { std::this_thread::sleep_for(time); };
};

HomeFolder homeFolderFor(Disk& disk, const PlaceOfApp& place, const Clock& clock = {});

// Removes the empty files that a crash can leave behind beside the app while homeFolderFor() tries to write. A file
// that another program holds takes some seconds, so do this in the background.
void removeLeftTries(Disk& disk, const PlaceOfApp& place);

} // namespace iconsequence
