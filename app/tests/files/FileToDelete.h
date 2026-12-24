#pragma once

#include "DeskRig.h"

namespace iconsequence::test {

inline bool isAtGitHub()
{
    return juce::SystemStats::getEnvironmentVariable("GITHUB_ACTIONS", {}).isNotEmpty();
}

// A song file on the real disk of Windows, for tests that use the real Recycle Bin. It leaves nothing in there.
struct FileToDelete {
    FileToDelete() { REQUIRE(file.replaceWithText(content)); }
    ~FileToDelete()
    {
        for (const auto& mine : inTheBin()) {
            mine.getSiblingFile("$I" + mine.getFileName().substring(2)).deleteFile(); // Says where it was.
            mine.deleteFile();
        }
    }

    bool isThere() const { return file.loadFileAsString() == content; }

    // The bin gives a file another name, with the same ending.
    juce::Array<juce::File> inTheBin() const
    {
        const juce::File bin{drive() + "$Recycle.Bin"};
        auto found = bin.findChildFiles(juce::File::findFiles, true, "$R*.rib");
        found.removeIf([this](const juce::File& one) { return one.loadFileAsString() != content; });
        return found;
    }

    juce::String drive() const { return file.getFullPathName().substring(0, 3); } // Such as C:\.

    const TemporaryFolder disk;
    const juce::File file = disk.folder.getChildFile("Night bus.rib");
    const juce::String content = juce::Uuid{}.toString();
};

} // namespace iconsequence::test
