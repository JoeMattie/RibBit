#pragma once

#include "AppFolders.h"
#include "songfile/storage/Disk.h"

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
    // Empty when there is none. It looks at the disk, so call what this gives on another thread.
    std::function<juce::File()> find(const juce::String& setting) const;
    // Where a copy of this file should go, for the same reasons. Call it on another thread.
    juce::File besides(const juce::File&) const;

private:
    juce::PropertySet& settings;
    const juce::File home;
    const juce::File homeInDocuments;
};

// A song or a sound was saved in this file. The next copy of the app looks where that was last, to bring the songs
// over. When this says no, try again later. Call it on another thread.
bool noteUsedHome(Disk&, const AppFolders&, const std::filesystem::path& saved);

} // namespace iconsequence
