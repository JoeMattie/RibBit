#pragma once

#include "HomeFolder.h"

namespace iconsequence {

// Where the app keeps files. The first three belong to the person. The others are the app's own.
//
// They are made when they are first needed. An empty one means that there is no such folder.
struct AppFolders {
    juce::File songs;
    juce::File exports;
    juce::File sounds;
    juce::File recovery;
    juce::File saves; // Notes about saving sounds and exports, so that a crash in the middle does no harm.

    // The folder with the songs, exports and sounds of this copy of the app. While it is empty, folders are remembered
    // by their whole path only, and nothing is written into the person's folders but their own files.
    juce::File home = {};
    juce::File homeInDocuments = {}; // Where all copies of the app were before they had folders of their own.
    bool homeTakesFiles = true;      // Else its songs are shown, but new files go into the one in Documents.
    juce::File usedHomes = {};       // The file for UsedFolders and SongFolders.
    juce::File spareSongs = {};      // For SpareCopies.
    HomeFolder found = {};           // How the app came to this home folder. It tells the person at the start.

    // It looks for the home folder, so ask once.
    static AppFolders ofThisUser();
    static AppFolders forApp(Disk& disk, const PlaceOfApp& place);
    // With the person's own folders in this one.
    static AppFolders in(const std::filesystem::path& folder);
};

// Where the app keeps songs. The first one is `songs`. If that takes no new ones, they go into the one in Documents.
std::vector<std::filesystem::path> songsFolders(const AppFolders&);

// Whether both names lead to the same folder.
bool isOneFolder(Disk&, const std::filesystem::path& one, const std::filesystem::path& other);

} // namespace iconsequence
