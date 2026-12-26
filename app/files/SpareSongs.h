#pragma once

#include "AppFolders.h"
#include "BackgroundWork.h"
#include "Question.h"
#include "songfile/storage/SpareCopies.h"

#include <atomic>
#include <map>

namespace iconsequence {

// Keeps a copy of each saved song and own sound in the app's private folder. At the start, it asks whether to bring
// those back whose folder is gone.
//
// It has a thread of its own, so a slow drive holds up nothing else. Deleting it finishes the copies of what was saved.
// Without a home folder it does nothing.
class SpareSongs final : private juce::Timer {
public:
    explicit SpareSongs(const AppFolders&, Disk& = realDisk());
    ~SpareSongs() override;

    // Set these before start().
    Ask ask;
    std::function<void(const juce::String&)> say; // For news that needs no answer.
    std::function<void()> songsCameBack;
    std::function<void()> soundsCameBack = [] {};

    bool keepsCopies() const { return folders.home != juce::File{} && folders.spareSongs != juce::File{}; }

    // Before anything is saved. It asks nothing yet.
    void start();
    // Asks about one folder after the other.
    void askAboutLostSongs();

    // Also for the copy of a song with 8 tracks that this save has made.
    void saved(const SaveEnd&);
    // Give what was in it, if it could be read.
    void deleted(const juce::File&, const std::optional<Checksum>& content);

    // What did not work before. It does this itself from time to time.
    void tryAgain();

    // For tests, which have to wait for it.
    bool isWorking() const { return background.isRunning(); }

private:
    struct SavedNow {
        std::optional<Checksum> replaced; // What was in the file until then, if there was one.
        std::optional<Checksum> content;
    };
    void makeCopies(Disk&);
    void keep(const juce::File&, const SavedNow&);
    void tellOfNoRoom();
    void bringBack(const SongsToBringBack&);
    void tellAbout(const SongsToBringBack&, const BroughtBack&);
    void drop(const SongsToBringBack&);
    void tidy();
    void timerCallback() override { tryAgain(); }

    const AppFolders folders;
    std::unique_ptr<SpareCopies> copies;    // Made and used on the thread of `background` only.
    std::map<juce::File, SavedNow> notKept; // These did not work, and it tries again.
    std::map<juce::File, std::optional<Checksum>> notForgotten;
    bool hasToldOfNoRoom = false;
    std::atomic<bool> isClosing = false;
    BackgroundWork background; // Goes first, after it has finished everything.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpareSongs)
};

} // namespace iconsequence
