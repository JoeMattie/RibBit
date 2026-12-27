#pragma once

#include "BackgroundWork.h"
#include "DriveQuestions.h"
#include "FileThen.h"
#include "LastFolders.h"
#include "LongWait.h"
#include "OpenSong.h"
#include "OtherFiles.h"
#include "Question.h"
#include "SavedPlaces.h"
#include "SongFiles.h"
#include "SpareSongs.h"

#include <deque>

namespace iconsequence {

// Everything a person can do with whole songs: New, Open, Save and the rest, and every question on the way.
//
// It draws nothing, and it works while the SONG window is closed. The keeper does the saving and decides about
// the dot. This decides what happens next, and asks.
//
// New, Open, Recover and closing the app take a few steps. While they run, or a question is open, another one of
// them does nothing. Editing and Save go on as usual while files are written.
//
// A drive can take as long as it likes, or never answer. To read a song and to delete one, there are threads for which
// nobody waits. Meanwhile no other song can be opened or deleted, but Save, Save as, the exports and closing work.
class SongDesk final : private juce::Timer {
public:
    SongDesk(Editor&, Workspace&, juce::PropertySet&, SongFiles);
    ~SongDesk() override;

    // Looks for songs that a crash left behind, and asks about them. Call it once the page can be seen.
    void start();
    // Call after every change of the song, undo and redo.
    void songChanged();

    // What the screen shows. `changes` tells its listeners about all of it, a moment later.
    juce::ChangeBroadcaster changes;
    juce::String title() const;
    bool hasUnsavedChanges() const { return keeper->hasUnsavedChanges(); }
    bool isSaving() const { return keeper->isSaving(); }
    juce::File file() const; // Of the open song. Empty when it has none.
    SeenFile fileAsSeen() const { return keeper->fileAsSeen(); } // The same one.
    // One more for each song that was opened from a file, so not for a new song or a recovery copy.
    int filesOpened() const { return openedFiles; }
    // Null while there is nothing to ask. It must be answered before anything else on the page can be used.
    const Question* question() const { return questions.empty() ? nullptr : &questions.front().question; }
    int questionNumber() const { return questions.empty() ? 0 : questions.front().number; } // A new one for each.
    void answer(int index);
    // Asks once the questions before it are answered. There is one thing to do for each answer, in the same order.
    // Those that are left out do nothing.
    void ask(Question, std::vector<std::function<void()>> then);

    // Songs from another folder can still come, and the app has been looking for them for longer than a second.
    bool isLookingForOldSongs() const { return looksForLong; }
    juce::File songsFolder() const { return folders.songs; }
    // One more each time that this may have changed a file of the person. Whoever shows a folder reads it again then.
    int filesChanged() const { return changedFiles; }
    const BrowsedDisk& diskToBrowse() const { return browsed; }

    // What the app has been waiting for since longer than a moment. Null when there is nothing. Until it is over, New,
    // Open and Delete do nothing, also not later.
    const questions::WaitsForDrive* waitsForDrive() const { return waiting.toSay(); }
    // Somebody does not want the song any more that is on its way. The open one stays, and the other one never comes late.
    // This works until the recovery copies of the open one begin to go, right before the other one takes its place. It
    // also takes back a Delete that the app has not asked about yet. One that was agreed to goes on.
    void stopWaiting();

    void newSong();
    // Waits until a question that is open has been answered. While a drive takes long, it says that this does not work.
    void open(const juce::File&);
    void save();
    void saveAs();
    void exportProjectFile();
    // Asks what kind of file, then stops the song and makes a sound file of it. Save and the rest go on meanwhile.
    void exportSound();
    // Null while no export as sound runs. `changes` tells when it starts and when it ends.
    SoundExport* runningExport() const { return sound->isRunning() ? sound.get() : nullptr; }
    void deleteSong(const juce::File&);

    // Stops the song, asks about an export that runs, finishes the other files, asks about unsaved changes and then
    // calls this, unless the person cancels. It waits until everything that the app had to say was read, but not for a
    // song that is being read or deleted.
    void close(std::function<void()> then);
    // After that, when the window has gone. Calls this when no song is being deleted any more and everything is noted. A
    // drive that does not answer holds it up for ever.
    void finishFiles(std::function<void()> then);
    // They have to be there for as long as close() can be called. They get spare copies like songs.
    void finishBeforeClosing(OtherFiles&);

    // So long, the first Save of a recovered song waits for songs that are still coming. Then it says that nothing was
    // saved. Their drive can be slow, or not answer at all.
    int millisecondsForSongs = 5'000;
    // So long, the app does not say that it waits for a drive.
    int millisecondsUntilSaying = 1'000;
    // So long, the drive of a place that somebody has chosen for a file has time to answer, and then to read what is in
    // that file now. Such as a long sound file on a slow drive in the network.
    int millisecondsForPlace = 5'000;
    int millisecondsForContents = 120'000;

    // For tests, which have to wait for it.
    bool isLookingAtDisk() const
    {
        return background.isRunning() || noting.isRunning() || sound->isWorking() || spare.isWorking() ||
               looksForFile > 0 || lookingForLeftCopies || filesToLookInto > 0 || isFindingName || isReading ||
               deleting.isWaiting() || goesNow;
    }

private:
    using Then = std::function<void()>;
    using ThenIfSaved = std::function<void(const SongState& saved)>; // Null when it was not.
    using GiveSong = std::function<void(Result<ReadSong>)>;
    using ThenEnd = std::function<void(const SaveEnd&)>;

    struct Asked {
        Question question;
        std::vector<Then> then;
        int number;
    };
    // Where another song comes from: nowhere, a file or a recovery copy.
    struct Source {
        juce::String name;
        std::function<void(const GiveSong&)> read;
        std::function<Question(const Error&)> couldNotRead;
    };
    // Where a file goes, and what the person agreed to replace there.
    struct Place {
        juce::File file;
        Agreed agreed;
        bool isThere = false; // Something with this name is there, even when it could not be read.
    };
    struct FailedSave {
        SaveEnd end;
        Place place;
        std::function<void(const Place&)> again;
        Then elsewhere;
        Then cancel;
        bool isForExport = false;
    };
    struct NameToSuggest {
        juce::String heading;
        juce::String folderSetting;
        juce::File usualFolder;
        juce::String title;
        juce::String ending;
        juce::File besides = {}; // A new name for a copy of this one. Empty to use the title.

        bool isForExport() const;
    };
    // What the person has agreed to: this song goes, as it was then. If they save after that, they have to be asked again.
    struct Leaving {
        SongState song;
        bool isSaved;
        int savesBegun;
    };
    // What to do about a place where nothing can be saved.
    struct Instead {
        Then elsewhere;
        Then cancel;
        bool isForExport = false; // Then only closing the app waits for the look at that place.
    };
    // It writes the song as it was when they asked for the export. By then, another one can be open.
    struct Export {
        NameToSuggest name;
        std::function<void(const Place&, ThenEnd)> write; // Tells the person which files it leaves behind.
        std::function<void(const juce::File&)> tellThatItIsThere;
    };

    bool hasNothingToAsk() const;
    bool canSave() const;
    bool isFree() const;
    void finish();
    void openWaiting();
    bool comesAfterLook(const Then& again);

    void replaceSong(const Source&);
    void readSong(const juce::File&, const GiveSong&);
    void whenSavesHaveEnded(const Then&);
    bool letGo();
    void putOnDesk(const Source&, const ReadSong&);
    void showNotOpened(const Source&, const Error&);
    void leaveSong(std::function<void(const Leaving&)> then);
    void dropCopies(const Leaving&, const Then& then);
    bool isStillAgreed(const Leaving&);
    void leaveExport(const Then& close);
    void finishOtherFiles(const Then& close);
    void closeSong(const Then& close);
    void closeAtLast(const Leaving&, const Then& close);

    void saveThen(const ThenIfSaved&);
    void askAboutRecoveredReplace(const ThenIfSaved&, bool afterUnreadable);
    // The file of a recovered song can have been brought over from the folder of another copy of the app. Then the song
    // belongs to the one here.
    void findFile(const std::function<void(bool isKnown)>& then = {});
    // Each time before a recovered song may replace a file. Songs can still be on their way, and one of them can be its
    // file.
    void settleFile(const std::function<void(bool isKnown)>& then);
    void tellCouldNotReplace(const ThenIfSaved&);
    void tellWhereItIs(bool wasRecovered);
    void saveAsThen(const ThenIfSaved&);
    void saveTo(const Place&, const ThenIfSaved&, bool isSaveAs = false);
    void writeTo(const Place&, const ThenIfSaved&, bool isSaveAs);
    void noteSaved(const juce::File& song);
    void exportSoundAs(const ExportChoices&, const SongState&);
    void startExport(const Export&);
    void choosePlaceFor(const Export&);
    void exportTo(const Place&, const Export&);
    void exportEnded();
    void askAfterFailedSave(const FailedSave&);
    void askAboutNameIsTaken(const FailedSave&, bool afterUnreadable = false);
    void askAboutReplacing(const Place&, Then replaceIt, Then elsewhere, Then cancel);
    // Tells the person which files a save has left, and only then lets the keeper forget them.
    void showFilesLeft(const SaveEnd&, const Then& then = {});
    void tellAboutOldSong(const SaveEnd&, const Then& then);
    void warnAboutLostParts(const Then& goOn, const Then& cancel);
    void chooseName(const NameToSuggest&, std::function<void(const std::optional<Place>&)> then);
    void chooseWithPlace(const NameToSuggest&, std::function<void(const std::optional<Place>&)> then, const Place&,
                         bool afterUnreadable = false);
    // Finds out what is in the file now. That is what the person agrees to replace, and nothing that comes later.
    void lookInto(const juce::File&, std::function<void(const Place&)> then, const Instead&);
    // Nobody may save over a song that is just being deleted, or the new one would go with it.
    void unlessItIsDeleted(const Place&, const Then&, const Instead&);

    void beginLook(bool isForExport);
    void endLook(bool isForExport, const Then& goOn);

    void deleteAsAsked(const juce::File& song);
    void finishDeleting();

    void askAboutNextCopy();
    void deleteCopy(const LeftCopy&);

    void stopPlaying();
    juce::String nameForSound() const;
    void changed() { changes.sendChangeMessage(); }
    void filesMayHaveChanged();
    bool isSongsFolderBesideTheApp() const;
    void timerCallback() override;

    Editor& editor;
    Workspace& workspace;
    juce::PropertySet& settings;
    const AppFolders folders;
    LastFolders lastFolders;
    const std::function<bool(const juce::File&)> moveToRecycleBin;
    const std::function<void(const juce::File&)> showInFolder;
    const std::function<void()> tidyUp;
    const BrowsedDisk browsed;
    Disk& chosenDisk;
    OtherFiles* otherFiles = nullptr;

    std::deque<Asked> questions;
    Then afterAllAnswers;
    Then afterExports;
    Then afterFailedSaves;
    Then afterLookForSong;
    Then afterAnyLook;
    int questionsAsked = 0;
    bool isBusy = false;         // Between two songs, or closing the app.
    bool isReading = false;      // A song that somebody opens. Its drive can take long.
    int timesLetGo = 0;          // Whatever began before the last time is not wanted any more.
    int savesBegun = 0;          // By the person, and not as a part of something else.
    bool isChoosingFile = false; // In one of the system's windows, or it is about to open.
    bool isFindingName = false;  // For that window.
    std::optional<FileThen> goesNow; // The song that is being deleted, until the keeper knows that it is gone.
    int filesToLookInto = 0;
    int looksForSong = 0; // Those that are not for an export.
    int exportsRunning = 0;
    int savesAsRunning = 0;
    int failedSavesBeingAnswered = 0;
    Then afterDeleting;
    Then afterAsking;
    std::optional<juce::File> waitingToOpen;
    juce::File opening; // Empty when no file is on its way to the desk.
    int openedFiles = 0;
    int changedFiles = 0;
    std::vector<LeftCopy> leftCopies;
    bool isStarting = false; // Until every recovery copy was asked about.
    bool lookingForLeftCopies = false; // Until the keeper answers its first look for recovery copies.
    bool isDroppingCopies = false; // Of the open song. From then on it goes, and nothing can hold that up.
    bool isPuttingSong = false;
    bool savingLosesParts = false;
    int looksForFile = 0;
    SavedPlaces savedPlaces;
    bool arePlacesNoted = true;
    int ticksOfLook = 0;
    bool looksForLong = false;

    // Last, so that they go first. No answer arrives after that.
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    LongWait waiting;
    LatestAnswer deleting;
    DriveQuestions places;
    BackgroundWork noting; // Of its own, so that Open and the rest do not wait for a drive that does not answer.
    BackgroundWork background;
    SpareSongs spare;
    std::unique_ptr<FileWindows> windows;
    std::unique_ptr<SoundExport> sound;
    std::unique_ptr<SongKeeper> keeper;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongDesk)
};

} // namespace iconsequence
