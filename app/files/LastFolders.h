#pragma once

#include "AppFolders.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNote.h"

namespace iconsequence {

// The folders that Open, Save as and the exports were in last. They are kept in the settings.
//
// A folder inside the home folder counts from there. So it is still right when the home folder was moved, when a stick
// has another drive letter, and in the next copy of the app. Any other folder counts only for the copy of the app in
// which the person chose it. So a new copy begins in its own home folder.
class LastFolders {
public:
    LastFolders(juce::PropertySet&, const AppFolders&);

    void remember(const juce::String& setting, const juce::File& used);
    void forget(const juce::String& setting);
    // Empty when there is none. It looks at the disk, so call what this gives on another thread.
    std::function<juce::File()> find(const juce::String& setting) const;
    // The same, but only for a folder inside this one, and it stays there whatever home folder that is in. Empty for
    // any other. This asks no disk.
    juce::File findInside(const juce::File& folder, const juce::String& setting) const;
    // The folder for new files that takes the place of this one: the same one in the home folder that counts now, or in
    // the one in Documents if the other takes no files. Call it on another thread.
    juce::File forNewFiles(const juce::File& folder) const;
    // Where a copy of this file should go, for the same reasons. Call it on another thread.
    juce::File besides(const juce::File&) const;

private:
    struct Kept {
        juce::File folder; // Empty when none counts here.
        bool isFromHome;   // It was kept as the way from the home folder.
    };
    Kept read(const juce::String& setting) const;

    juce::PropertySet& settings;
    const juce::File home;
    const juce::File homeInDocuments;
    const juce::File homeForNewFiles;
};

// The home folder of any copy of the app that this one is in. Empty when there is none. Call it on another thread.
juce::File homeAround(const juce::File& folder, const juce::File& homeInDocuments);

// For the parts of the storage that know nothing of the app's folders.
HomeOfSongs homeOf(Disk&, const AppFolders&);
UserFolders userFolders(const AppFolders&);

} // namespace iconsequence
