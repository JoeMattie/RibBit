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

// The folder that has the person's Songs, Exports, Sounds and Effects in it: the one of RibBit.exe, or RibBit in
// Documents.
struct HomeFolder {
    std::filesystem::path folder;             // Need not be there yet.
    std::optional<WhyDocuments> whyDocuments; // Empty when it is the folder of the app.
    bool canWrite = true;                     // Else songs are beside the app, but it takes no new files.
    bool leavesSongs = false; // Songs, sounds or presets lie beside an app inside a zip, and it does not show them.
    bool isOfOtherPerson = false;   // The Documents that take new files are those of another account, the one of an
                                    // administrator. Usual starts do not find what is saved there.
    bool isOnOtherAccount = false;  // The same account, also when the songs are beside the app and it can save there.
                                    // The spare copies and the list of home folders are those of that person.
    std::filesystem::path app = {}; // The folder of the program.

    // Whether the next start will find the same one. If not, songs of other copies of the app must not come here.
    bool isLasting() const;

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
// Whether the app runs on the account of the person whose desktop this is. Empty when Windows does not tell. It can
// ask another computer that keeps the accounts, and that can take a while.
std::optional<bool> isAccountOfSession();
// After "Run as administrator" with the password of somebody else, or when Windows has an account of its own for that.
// The app has the Documents of that account then.
bool isRunByOtherAdministrator();

struct PlaceOfApp {
    bool isOnWindows = false;
    std::filesystem::path app;                   // The folder of the program.
    std::filesystem::path temporary;             // Where the system wants temporary files. Unpackers use it, too.
    std::vector<std::filesystem::path> programs; // Where the system wants programs.
    std::filesystem::path documents;             // The home folder there.
    Rights rights = Rights::unknown;             // Counts as a usual start, and so do all but the raised ones.
    // Than the person whose desktop this is. Asked at most once, and only when it matters.
    std::function<bool()> isOtherAdministrator = [] { return false; };

    static PlaceOfApp ofThisApp(); // Only Windows gets all of it.
};

// Tests pass one of their own.
struct Clock {
    std::function<std::chrono::steady_clock::time_point()> now = std::chrono::steady_clock::now;
    std::function<void(std::chrono::milliseconds)> wait = [](auto time) { std::this_thread::sleep_for(time); };
};

HomeFolder homeFolderFor(Disk& disk, const PlaceOfApp& place, const Clock& clock = {});

// Tries it with an empty file that goes at once. Only an attempt shows what rights, a switch on the stick or a
// protection of folders allow.
bool canWriteIn(Disk& disk, const std::filesystem::path& folder);

// Removes the empty files that a crash can leave behind beside the app while homeFolderFor() tries to write. A file
// that another program holds takes some seconds, so do this in the background.
void removeLeftTries(Disk& disk, const PlaceOfApp& place);

} // namespace iconsequence
