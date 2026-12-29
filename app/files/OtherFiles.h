#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/SaveEnd.h"

#include <filesystem>
#include <functional>
#include <optional>

namespace iconsequence {

// A song or a sound that somebody has deleted in the app, or that is in another file now.
struct DeletedFile {
    std::filesystem::path file;
    std::optional<Checksum> content; // If somebody could read it.
    HomeThen home;                   // Where that was. Another stick can have the same letter a moment later.
};

// Files that have to be on the disk before the app closes, besides the song: the person's own sounds, and their presets
// for effects.
//
// SongDesk also keeps spare copies of them, as it does for songs.
class OtherFiles {
public:
    virtual ~OtherFiles() = default;

    // Finishes every file, and asks about what would be lost. Then says whether the app may close.
    virtual void finish(std::function<void(bool mayClose)> then) = 0;
    // Whether nothing new has come since then.
    virtual bool areFinished() const = 0;

    // SongDesk sets these, to hear about every change.
    std::function<void(const SaveEnd&)> fileWasSaved = [](auto&&...) {};
    std::function<void(const DeletedFile&)> fileIsGone = [](auto&&...) {};
    std::function<void(const RenameEnd&)> fileWasRenamed = [](auto&&...) {}; // Or it is in another folder.
    // Files have come into their folder, such as from the spare copies.
    virtual void lookForNew() {}
    // New files go into this folder from now on, or into the usual one when it is empty. It is there right now.
    virtual void newFilesGoTo(const juce::File&) {}
    // SongDesk sets this, too. Asks the app to look at the chosen folder before new files go there, and calls `then`
    // when it knows.
    std::function<void(std::function<void()>)> lookBeforeNewFile = [](std::function<void()> then) { then(); };
    // SongDesk sets this, too. That folder was gone, so something new went to the usual one.
    std::function<void()> chosenFolderIsGone = [] {};
};

} // namespace iconsequence
