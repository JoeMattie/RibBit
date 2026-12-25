#pragma once

namespace iconsequence {

class Disk;
struct PlaceOfApp;

// Where the app keeps files. The first three belong to the person. The others are the app's own.
//
// They are made when they are first needed. An empty one means that there is no such folder.
struct AppFolders {
    juce::File songs;
    juce::File exports;
    juce::File sounds;
    juce::File recovery;
    juce::File saves; // Notes about saving sounds and exports, so that a crash in the middle does no harm.

    static AppFolders ofThisUser();
    static AppFolders forApp(Disk& disk, const PlaceOfApp& place);
    // With the person's own folders in this one.
    static AppFolders in(const std::filesystem::path& home);
};

} // namespace iconsequence
