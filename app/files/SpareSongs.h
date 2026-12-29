#pragma once

#include "AppFolders.h"
#include "BackgroundWork.h"
#include "OtherFiles.h"
#include "Question.h"
#include "songfile/storage/SongPlace.h"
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
    explicit SpareSongs(const AppFolders&, Disk& usedDisk = realDisk());
    ~SpareSongs() override;

    // Set these before start().
    Ask ask;
    std::function<void(const juce::String&)> say; // For news that needs no answer.
    std::function<void()> songsHaveCome;
    std::function<void()> otherFilesHaveCome = [] {}; // Sounds and presets.

    // Not on the account of an administrator that somebody has only borrowed for this start. Its copies are of other
    // songs, and only its own person can say what happens to them.
    bool keepsCopies() const
    {
        return folders.home != juce::File{} && folders.spareSongs != juce::File{} && !folders.found.isOnOtherAccount;
    }

    // Before anything is saved. It asks nothing yet.
    void start();
    // Brings over or asks about one folder after the other.
    void lookForSongsElsewhere();

    // Also for the copy of a song with 8 tracks that this save has made.
    void saved(const SaveEnd&);
    // Instead of saved(), if the file got another name right after that save. Without a save, it tells only of the name.
    void renamed(const RenameEnd&, const SaveEnd& before = {});
    void deleted(const DeletedFile&);

    // The home folders that this song can be in: the one that new songs go into, the one beside the app if that is
    // another one, and that of another copy of the app if the song is in there. It looks at the disk, so call what this
    // gives on another thread. That can also be after this object is gone.
    std::function<std::vector<std::filesystem::path>()> homesFor(const juce::File& song) const;

    // Whether this file is in the folder of another copy of the app. Nothing when nobody can say.
    // It looks at the disk, so call what this gives on another thread.
    std::function<std::optional<bool>()> isElsewhere(const std::filesystem::path& song) const;

    // What did not work before. It does this itself from time to time.
    void tryAgain();

    // Songs can still come over or back without anybody having to answer first.
    bool isLookingForSongs() const { return isLooking; }
    // Once that is over, and songsHaveCome was called for all of them. This can be at once.
    void whenNoSongsCome(std::function<void()> then);

    // For tests, which have to wait for it.
    bool isWorking() const { return background.isRunning(); }

private:
    // Somebody has saved, renamed or deleted a song or a sound.
    struct Change {
        std::filesystem::path file;
        HomeThen home;
        std::optional<Checksum> content;  // What was saved, renamed or deleted.
        std::optional<Checksum> replaced; // What was in the file until this save, if there was one.
        bool isDeleted = false;
        std::filesystem::path fileBefore = {}; // Only when it was renamed.
        HomeThen homeBefore = {};
    };
    // For the songs of one home folder. Made and used on the thread of `background` only.
    struct Home {
        std::unique_ptr<SpareCopies> copies;
        std::unique_ptr<SongsAtStart> atStart; // Not for the folder of another copy of the app.
    };

    std::unique_ptr<SpareCopies> openCopies(Disk&, const HomeOfSongs&) const;
    Home openHome(Disk&, const AppFolders&) const;
    std::vector<std::filesystem::path> homes() const;
    // The file decides, and not where new ones go. Null when there are no copies of it, and nothing when nobody can say
    // that just now.
    std::optional<Home*> homeOfFile(const std::filesystem::path&, const HomeThen&);
    std::optional<Home*> otherHomeOfFile(const std::filesystem::path&, const HomeThen&,
                                         const std::vector<UsedFolder>& row);
    bool hasMarkOf(const UsedFolder&, const HomeThen&) const;
    void followNext(const Change&);
    void followAll();
    void follow(const Change&);
    std::optional<Home*> homeThatKeeps(const Change&);
    static bool forget(const Home&, const Change&);
    void tryLater(const Change&);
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

    Disk& disk;
    const AppFolders folders;
    const juce::File homeBesideTheApp; // Only when new songs go somewhere else.
    Home forNewSongs;
    Home besideTheApp;
    std::map<std::filesystem::path, Home> otherHomes; // Of other copies of the app, by their folder.
    std::vector<Change> notDone; // These did not work, and it tries again. Renames come first, then the oldest one.
    std::map<std::filesystem::path, SongsElsewhere> answersNotNoted; // "Leave them there", by their folder.
    bool mustLookAgain = false;
    bool isLooking = false;
    bool hasToldOfNoRoom = false;
    std::atomic<bool> isClosing = false;
    BackgroundWork background; // Goes first, after it has finished everything.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpareSongs)
};

} // namespace iconsequence
