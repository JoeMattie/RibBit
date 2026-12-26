#pragma once

#include "AppFolders.h"
#include "BackgroundWork.h"
#include "Question.h"
#include "songfile/storage/SongsAtStart.h"

#include <atomic>
#include <map>

namespace iconsequence {

// Sees to it that songs and own sounds do not stay behind. At the start, it brings them over from the folders of other
// copies of the app, and asks about it where the rules say so. It keeps a spare copy of each one that is saved, and
// offers those whose folder is gone.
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
    std::function<void()> songsHaveCome;
    std::function<void()> soundsHaveCome = [] {};

    bool keepsCopies() const { return folders.home != juce::File{} && folders.spareSongs != juce::File{}; }

    // Before anything is saved. It asks nothing yet.
    void start();
    // Brings over or asks about one folder after the other.
    void lookForSongsElsewhere();

    // Also for the copy of a song with 8 tracks that this save has made.
    void saved(const SaveEnd&);
    // Give what was in it, if it could be read.
    void deleted(const juce::File&, const std::optional<Checksum>& content);

    // What did not work before. It does this itself from time to time.
    void tryAgain();

    // Songs can still come over or back without anybody having to answer first.
    bool isLookingForSongs() const { return isLooking; }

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
    GoOn untilClosing() const;
    void decide(const NextSongs&);
    void askPerson(Question, std::vector<std::function<void()>>);
    void waitForOther(); // For the other running copy of the app, which is at it.

    void decideAboutLost(const SongsToBringBack&);
    void bringBack(const SongsToBringBack&);
    void tellAbout(const SongsToBringBack&, const BroughtBack&);
    void drop(const SongsToBringBack&);

    void decideAboutOthers(const SongsElsewhere&);
    void bringOver(const SongsElsewhere&);
    void tellAbout(const SongsElsewhere&, const BroughtOver&);
    void askAboutMissing(const SongsElsewhere&, const std::vector<NotBrought>&, std::optional<DiskResult> stoppedBy);
    void leaveThere(const SongsElsewhere& shown);
    void noteAnswers();

    void haveCome();
    void tidy();
    void timerCallback() override { tryAgain(); }

    const AppFolders folders;
    std::unique_ptr<SpareCopies> copies;    // Made and used on the thread of `background` only.
    std::unique_ptr<SongsAtStart> atStart;  // The same.
    std::map<juce::File, SavedNow> notKept; // These did not work, and it tries again.
    std::map<juce::File, std::optional<Checksum>> notForgotten;
    std::map<std::filesystem::path, SongsElsewhere> answersNotNoted; // "Leave them there", by their folder.
    bool mustLookAgain = false;
    bool isLooking = false;
    bool hasToldOfNoRoom = false;
    std::atomic<bool> isClosing = false;
    BackgroundWork background; // Goes first, after it has finished everything.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpareSongs)
};

} // namespace iconsequence
