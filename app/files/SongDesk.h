#pragma once

#if defined(__EMSCRIPTEN__)
#include "../browser/desktop/SongDesk.h"
#else

#include "../controls/SongAside.h"
#include "BackgroundWork.h"
#include "ChosenFolder.h"
#include "DriveWait.h"
#include "FileThen.h"
#include "LastFolders.h"
#include "LatestAnswer.h"
#include "OpenElsewhere.h"
#include "OtherFiles.h"
#include "Question.h"
#include "SavedPlaces.h"
#include "SongFiles.h"
#include "SpareSongs.h"
#include "songfile/storage/SeveralFiles.h"

#include <deque>
#include <map>

namespace iconsequence {

// Everything a person can do with whole songs: New, Open, Save and the rest, and every question on the way.
//
// It draws nothing, and it works while the SONG window is closed. The keeper does the saving and decides about
// the dot. This decides what happens next, and asks.
//
// New, Open, Recover and closing the app take a few steps. While they run, or a question is open, another one of
// them does nothing. Editing and Save go on as usual while files are written.
class SongDesk final : private juce::Timer, private Workspace::Listener {
public:
    SongDesk(Editor&, Workspace&, juce::PropertySet&, SongFiles);
    ~SongDesk() override;

    // Two songs can be open, A and B. One of them is in view, and the rest of this class is about that one. The other
    // stays just as it was left, with its file and what is not saved, and it plays on. B is a new song when it is shown
    // first. It closes by itself when it is left and nobody has done anything there.
    WhichSong songInView() const { return placeOf(*inView); }
    bool isOpen(WhichSong) const;
    bool hasOpen(Identity song) const; // In view or not.
    SongState songNotInView() const { return isBOpen ? aside->snapshot() : nullptr; } // Null without one.
    bool hasUnsavedChanges(WhichSong) const;
    // The one that is heard, in view or not. Nothing while both are stopped. `changes` tells when it is another one,
    // and nothing about its steps.
    std::optional<WhichSong> songPlaying() const;
    // Not while a question is open, and not before a Save as has ended. An ordinary Save goes on in its own song.
    // `changes` tells when they can again, and not always when they cannot any more.
    bool canChangeSongs() const { return isFree() && inView->savesAsRunning == 0; }
    void show(WhichSong);
    // The song that is not in view, for the marks in the list of songs. It has no files while only one is open, and a
    // file that is still on its way into it does not count yet.
    OpenElsewhere otherSong() const;
    // The other song can come into view between a press and the answer of a drive. What was pressed is still for the
    // song that was in view then. Without a place, it is for the one that is in view now.
    using PressedIn = std::optional<WhichSong>;

    // Looks for songs that a crash left behind, and asks about them. Call it once the page can be seen.
    void start();
    // Call after every change of the song, undo and redo.
    void songChanged();
    // See SongKeeper::asWritten. For both songs, and set by whoever knows where their sounds come from.
    std::function<SongState(const SongState&)> asWritten;

    // What the screen shows. `changes` tells its listeners about all of it, a moment later.
    juce::ChangeBroadcaster changes;
    juce::String title() const; // The name of the song's file. Without a file, what was typed.
    bool hasUnsavedChanges() const { return inView->keeper->hasUnsavedChanges(); }
    bool isSaving() const { return inView->keeper->isSaving(); }
    juce::File file() const; // Of the open song. Empty when it has none.
    // One more for each song that came into view from a file, so not for a new song or a recovery copy.
    int filesOpened() const { return openedFiles; }
    // One more for each of them, also for a new one, and each time that the other of two songs comes into view.
    int songsOpened() const { return openedSongs; }
    // Null while there is nothing to ask. It must be answered before anything else on the page can be used.
    const Question* question() const { return questions.empty() ? nullptr : &questions.front().question; }
    int questionNumber() const { return questions.empty() ? 0 : questions.front().number; } // A new one for each.
    // Whether somebody has tried to close the app while this question was in front.
    bool isClosingHeldUp() const { return !questions.empty() && questions.front().holdsUpClosing; }
    // With the number of the question that it is for. A click counts a moment after the press, and by then another
    // question can be there.
    void answer(int index, int number);
    // Asks once the questions before it are answered. There is one thing to do for each answer, in the same order.
    // Those that are left out do nothing.
    void ask(Question, std::vector<std::function<void()>> then);
    // The same for a question about the song in view. While two are open, it says which one that is.
    void askAboutSong(Question question, std::vector<std::function<void()>> then)
    {
        askAbout(*inView, std::move(question), std::move(then));
    }

    // Songs from another folder can still come, and the app has been looking for them for longer than a second.
    bool isLookingForOldSongs() const { return looksForLong; }
    juce::File usualSongsFolder() const { return folders.songs; }
    // The one that the person has chosen in Settings. Empty while there is none, or while it is gone.
    juce::File chosenSongsFolder() const { return forSongs.places().isGone ? juce::File{} : forSongs.places().chosen; }
    // Looks again whether one that was gone is back. `changes` of that folder tells about it later.
    void lookForSongsFolder();
    // One more each time that this may have changed a file of the person. Whoever shows a folder reads it again then.
    int filesChanged() const { return changedFiles; }
    const BrowsedDisk& diskToBrowse() const { return browsed; }

    void newSong();
    // Starts a fresh detached song populated from this file without binding to its path.
    void newFromFile(const juce::File&, PressedIn = {});
    // The configured default template file for new songs and startup. Empty without a songs folder or setting.
    juce::File defaultTemplate() const;
    juce::File activeDefaultTemplate() const;
    void setDefaultTemplate(const juce::File& song);
    // Replaces the open song directly without modal prompts (used by local automation/MCP tools).
    Status openSongDirect(Song, const juce::File& file = {}, std::optional<Checksum> content = std::nullopt,
                          const ReadReport& report = {});
    // Saves serialized song text directly while enforcing .rib, Song B, keepOriginal, and overwrite protections.
    Result<juce::File> saveSongDirect(const std::optional<juce::File>& explicitPath, std::string_view serializedText);
    // Waits until a question that is open has been answered. A song that is not in view gets its file there.
    void open(const juce::File&, PressedIn = {});
    void save() { saveSong(*inView); }
    void saveAs() { saveSongAs(*inView); }
    // Goes on with a new file in this folder. A song that is there already is only replaced after a question.
    void saveNew(const std::filesystem::path& folder, const juce::String& title) { saveNew(*inView, {folder, title}); }
    // Goes on with a new file beside the one that the song has, which stays as it was last saved. Its name has the
    // number after the highest one that is in the folder by then, so no other file is ever in the way. It does nothing
    // for a song without a file.
    void saveNewVersion() { saveNextVersion(*inView, {}); }
    // Asks, and then puts the open song into the file of another one and goes on with that.
    void overwrite(const juce::File& other, const juce::String& remark, PressedIn = {});
    // Saves the song and gives its file this title as its name. No other file is ever replaced, and if the file cannot
    // get that name, the song is saved under the old one. It does nothing while canRename() is false.
    void rename(const juce::String& title);
    // The same, and then the other versions of the song get their new names. Nothing begins if one of all these names
    // is taken, if one of these files is open in the other place, or if the folder has versions of the new title. The
    // others are not written.
    void renameAll(const juce::String& newTitle, const std::vector<FileStep>& others);
    // Whether Save has to ask for another place, because the file that the song came from stays as it is.
    bool needsOtherFile() const;
    bool canRename() const; // Not without a file of its own, or with one that Save may not simply replace.
    void exportProjectFile();
    // Asks what kind of file. For a sound file, the song stops, and Save and the rest go on meanwhile. A MIDI file
    // takes no time to speak of, so the song plays on.
    void exportSound();
    // Makes a PNG file with the name of this song file, beside it. The drawing runs on another thread.
    void savePicture(const juce::File& song, std::function<juce::Image()> draw);
    // Null while no export as sound runs. `changes` tells when it starts and when it ends.
    SoundExport* runningExport() const { return sound->isRunning() ? sound.get() : nullptr; }
    // Where new files go, for the page with the settings.
    std::array<ChosenFolder*, 4> chosenFolders() { return {&forSongs, &forExports, &forSounds, &forPresets}; }
    // Asks for another folder in the system's window.
    void chooseFolder(ChosenFolder&);
    void deleteSong(const juce::File&);
    // Asks once for all versions of a song. They go one after the other, so the newest belongs at the end. Only these
    // files go, and only if they have not changed since the question. None of them can be the open song.
    // One that is open in the other place stays, and the question says so.
    void deleteVersions(const juce::String& title, const std::vector<juce::File>&, PressedIn = {});
    // Puts songs into another folder on the same drive. No other file is ever replaced. If something is in the way of
    // one of them, nothing begins. A song that cannot go stays as it is. The open song stays open, with what is not
    // saved. When some of several have stayed, the desk asks whether to try again. `then` hears how it went at last. It
    // comes once, and it can be at once.
    void moveSongs(const std::vector<juce::File>&, const juce::File& folder,
                   std::function<void(const SeveralFilesEnd&)> then, PressedIn = {});

    // Stops the song, asks about an export that runs, finishes the other files, asks about unsaved changes and then
    // calls this, unless the person cancels. It waits until everything that the app had to say was read. A message that
    // is in front goes, and one behind it is shown. For any other question it does nothing, except that
    // isClosingHeldUp() is true from then on.
    void close(std::function<void()> then);
    // They have to be there for as long as close() can be called. They get spare copies like songs. Call it once for
    // each of them.
    void finishBeforeClosing(OtherFiles&);
    // The same for the sounds, and for the presets of a kind of effect. New ones go into the folder that the person has
    // chosen for them.
    void finishSoundsBeforeClosing(OtherFiles& files) { finishInChosen(files, forSounds); }
    void finishPresetsBeforeClosing(OtherFiles& files) { finishInChosen(files, forPresets); }

    // So long, the first Save of a recovered song waits for songs that are still coming. Then it says that nothing was
    // saved. Their drive can be slow, or not answer at all.
    int millisecondsForSongs = 5'000;

    // For tests, which have to wait for it.
    bool isLookingAtDisk() const
    {
        return background.isRunning() || noting.isRunning() || forSongs.isWorking() || forExports.isWorking() ||
               forSounds.isWorking() || forPresets.isWorking() || sound->isWorking() || smallFiles.isWorking() ||
               spare.isWorking() || looksForFile > 0 || lookingForLeftCopies || lookToOpen.isWaiting() ||
               findName.isWaiting() ||
               songA.lookAtNewFile.isWaiting() || (songB != nullptr && songB->lookAtNewFile.isWaiting());
    }
    bool isChangingFiles() const { return isChangingFile; } // From the first of several to the last.

private:
    using Then = std::function<void()>;
    using ThenIfSaved = std::function<void(const SongState& saved)>; // Null when it was not.
    using GiveSong = std::function<void(Result<ReadSong>)>;
    using ThenEnd = std::function<void(const SaveEnd&)>;
    using ThenChanged = std::function<void(const SeveralFilesEnd&)>;

    struct Asked {
        Question question;
        std::vector<Then> then;
        int number;
        bool holdsUpClosing = false;
    };
    using AskToSave = std::function<Question(const juce::String& title)>;
    // Where another song comes from: nowhere, a file or a recovery copy.
    struct Source {
        juce::String name;
        std::function<void(const GiveSong&)> read;
        std::function<Question(const Error&)> couldNotRead;
        std::optional<int> selectedRow = std::nullopt; // Without one, the whole first column is selected.
        AskToSave askToSave = questions::saveChanges;
        bool comesIntoView = false; // Else it stays aside when it is for the song that is not in view.
        bool isNewFromFile = false;
        Then tellMore = {}; // Once the song is there.
    };
    // Where a file goes, and what the person agreed to replace there.
    struct Place {
        juce::File file;
        Agreed agreed;
        bool isThere = false; // Something with this name is there, even when it could not be read.
        // For a new version: the names that it has tried, with this one. If somebody else has just taken it, the next
        // number is tried, and nobody is asked.
        std::vector<std::string> triedVersions = {};
        bool hasTwoNames = false; // Its data, on a stick. So nobody can replace it.
    };
    // Its path can be a link. The keeper follows those only once the song is open or saved.
    struct FileOnItsWay {
        juce::File file;
        std::filesystem::path real = {}; // Where it leads. Empty until its drive has said so.
    };
    struct OpenSong;
    struct FailedSave {
        OpenSong& own;
        SaveEnd end;
        Place place;
        std::function<void(const Place&)> again;
        Then elsewhere;
        Then cancel;
        bool isOwnFile = false; // Of the open song. It can have another place by the time of the answer.
        bool answersSave = false; // The question is for a Save that waits, too, which would only ask it again.
    };
    // A Save as of which nobody knows yet how it ended, because its drive does not say. The keeper goes on trying.
    struct OpenSaveAs {
        Place place;
        KeeperTrouble trouble;
        std::filesystem::path before; // The song's file until then. It has worked when there is another one.
    };
    struct NameToSuggest {
        OpenSong& own; // The song that gets the name, or that somebody exports.
        juce::String heading;
        juce::String folderSetting; // Where it remembers the folder. Empty to forget it.
        ChosenFolder& folder;
        juce::String title;
        juce::String ending;     // All that comes after the title.
        juce::File besides = {}; // A new name for a copy of this one. Empty to use the title.
    };
    // Files that go or get another place, as one piece of work.
    struct FileWork {
        OpenSong& own; // The song that was in view when it began.
        std::vector<FileStep> steps;
        std::function<void(const FileStep&, SeveralFilesParts::Tried)> doStep;
        juce::String where; // The others are there by then, such as "in Drafts".
        ThenChanged then;   // Once the person has heard of what has stayed.
        std::vector<FileThatStays> leftOut = {}; // Nobody tries them, such as one that is open in the other place.
        std::vector<FileThatStays> told = {};    // Before Try again, which leaves them out.
    };
    // What the person has agreed to: this song goes, as it was then.
    struct Leaving {
        OpenSong& own;
        SongState song;
        bool isSaved;
    };
    struct NewFile {
        std::filesystem::path folder;
        juce::String title;

        juce::File file() const;
    };
    // A song that is open, with what belongs to it alone. An answer can come after the other song has come into view.
    // So each piece of work keeps hold of the song that it began with, and that one is always called `own`. The notes
    // to save are those of snapshotOf(own), because the editor has only the song in view.
    struct OpenSong {
        juce::File toldFile = {};  // Whose title the keeper has heard.
        FileOnItsWay opening = {}; // No file when none is on its way into it.
        bool isNewFromFile = false;
        bool savingLosesParts = false;
        int savesAsRunning = 0;
        FileOnItsWay savingAs = {};      // Where the last one of them goes.
        LatestAnswer lookAtNewFile = {}; // Where that leads. Nobody waits for its drive.
        std::optional<OpenSaveAs> openSaveAs = {};
        // For whatever else is going on. It goes ahead as soon as that is over, however it ends. Only one that belongs
        // to a Save as ends with that.
        bool saveWaits = false;
        std::optional<NewFile> newFileWaits = {}; // The same for a Save new.
        int failedSavesBeingAnswered = 0;
        Then afterFailedSaves = {};
        std::unique_ptr<SongKeeper> keeper; // Last, so that it goes first. No answer arrives after that.

        juce::File file() const; // Empty when it has none.
        // That one, and the file of a Save as that runs, or of which nobody knows yet how it ended.
        std::vector<std::filesystem::path> ownFiles() const;
        OpenElsewhere files(WhichSong itsPlace) const; // Also the one that is on its way into it.
        // A Save from before the Save new was for the file that the song has now. Without one, the new file is enough.
        bool isSaveForOwnFile() const
        {
            return saveWaits && (!newFileWaits || keeper->nextSave() == NextSave::goesAhead);
        }
        bool isSavingAs() const { return savesAsRunning > 0 || openSaveAs; } // The old file has to stay as it is.
        // One that comes during a Save as is for the new file. Either that is written, with everything, or the old file
        // stays as it is, and so does the dot. While another Save as is not over yet, the Save still waits for that.
        void leaveSaveToSaveAs();
    };
    struct FileToOpen {
        juce::File file;
        WhichSong place;
    };
    // It writes the song as it was when they asked for the export. By then, another one can be open.
    struct Export {
        NameToSuggest name;
        std::function<void(const Place&, ThenEnd)> write; // Tells the person which files it leaves behind.
        std::function<void(const juce::File&)> tellThatItIsThere;
    };

    bool isFree() const;
    bool isFreeOrSaysWhy(); // For what a person begins. It says what the app waits for, unless a question shows it.
    void tellWhatItWaitsFor();
    juce::String whatItWaitsFor();
    // Until the drive of a song that opens has answered. After some seconds without an answer, whoever wants to do
    // something else is asked whether to go on without that song.
    void waitForDrive(const juce::String& fileName);
    void driveHasAnswered();
    void driveTakesLong();
    void openNothing();
    void startWith(OpenSong& own); // The one that another song replaces, or that gets another name or closes.
    void finish();
    void doWhatWaits();

    WhichSong placeOf(const OpenSong& own) const { return &own == &songA ? WhichSong::a : WhichSong::b; }
    // B can have closed by itself since then. It opens again, as the new song that it was.
    OpenSong& songAt(PressedIn);
    juce::String titleWithPlace(const OpenSong& own) const; // For a question. The place only while two songs are open.
    void askAbout(const OpenSong& own, Question, std::vector<Then>);
    // For an answer. When it has to wait, the person sees why.
    void showWhenFree(WhichSong);
    SongState snapshotOf(const OpenSong& own) const; // Also of the one that is not in view.
    OpenElsewhere elsewhere(const OpenSong& own) const; // No files while no other song is open.
    std::vector<OpenSong*> allSongs(); // Also B when it has closed, because its keeper goes on.
    void makeSongB();
    void startNewSong(OpenSong&, const juce::File& templateFile);
    void readTemplate(const juce::File&, std::function<void(Song)>);
    void changeSongs(); // Whatever runs.
    void closeUntouchedB();
    bool isBeingLeft(const OpenSong& own) const { return isBusy && (isClosing || &own == busyWith); }
    // Runs when no save of any song runs.
    void whenNoSaveRuns(const Then&);
    // Nothing is opened that is open in the other place. It looks at the disk for that.
    void openUnlessOther(OpenSong& own, const juce::File&, const Then& open);
    // Goes ahead unless this file is open in the other place. Then it answers as a save that was refused.
    void unlessOther(const OpenSong& own, const juce::File&, const Then& goAhead, const ThenEnd& refuse);

    void replaceSong(OpenSong& own, const Source&);
    void putOnDesk(OpenSong& own, const Source&, const ReadSong&);
    void showNotOpened(OpenSong& own, const Source&, const Error&);
    void leaveSong(OpenSong& own, const AskToSave&, std::function<void(const Leaving&)> then);
    // Asks about the song in view, and then about the other one if it is open.
    void leaveAllSongs(std::function<void(const std::vector<Leaving>&)> then);
    // From this one on. Those that are saved have none to drop.
    void dropCopies(const std::vector<Leaving>&, const Then& then, std::size_t first = 0);
    bool isStillAgreed(const Leaving&);
    bool areStillAgreed(const std::vector<Leaving>&); // Else they all stay, with their recovery copies.
    void stayWith(const std::vector<Leaving>&);
    void readMessageInFront();
    void leaveExport(const Then& close);
    void finishOtherFiles(const Then& close, std::size_t first = 0);
    void closeSong(const Then& close);
    void noteAtLast(const Then& then);
    void closeAtLast(const std::vector<Leaving>&, const Then& close);

    SongState songIn(const OpenSong& own, const juce::File&) const; // With the title that it has in this file.
    void listenTo(OpenSong& own);
    void tellKeeper(OpenSong& own);
    juce::String titleOf(const OpenSong& own) const;
    void renameFrom(OpenSong& own, const std::string& newTitle, const std::vector<FileStep>& others);
    void renameTo(OpenSong& own, const std::filesystem::path& newFile, const Place& now,
                  const std::vector<FileStep>& others);
    void renameOthers(OpenSong& own, const std::vector<FileStep>&);
    void putTitleBack(OpenSong& own);
    void saveSong(OpenSong& own);
    void saveSongAs(OpenSong& own);
    void saveNew(OpenSong& own, const NewFile&);
    void saveNewThen(OpenSong& own, const NewFile&, const ThenIfSaved&);
    void overwrite(OpenSong& own, const juce::File& other, const juce::String& remark);
    void saveThen(OpenSong& own, const ThenIfSaved&);
    void saveAtLast(); // Whatever waits, in every song that is open.
    void saveAtLast(OpenSong& own);
    void tellSaveAsFailed(OpenSong& own, const ThenIfSaved&);
    void giveUp(OpenSong& own, const KeeperTrouble&);
    void askAboutRecoveredReplace(OpenSong& own, const ThenIfSaved&);
    // The file of a recovered song can have been brought over from the folder of another copy of the app. Then the song
    // belongs to the one here.
    void findFile(OpenSong& own, const std::function<void(bool isKnown)>& then = {});
    // Each time before a recovered song may replace a file. Songs can still be on their way, and one of them can be its
    // file.
    void settleFile(OpenSong& own, const std::function<void(bool isKnown)>& then);
    void tellCouldNotReplace(OpenSong& own, const ThenIfSaved&);
    void tellWhereItIs(const OpenSong& own, bool wasRecovered);
    void saveAsThen(OpenSong& own, const ThenIfSaved&, const juce::String& suggestedTitle = {});
    Place placeNow(const OpenSong& own, const Place& asked, bool isOwnFile) const;
    void saveTo(OpenSong& own, const Place&, const ThenIfSaved&, bool isSaveAs = false);
    void saveNextVersion(OpenSong& own, const std::vector<std::string>& tried);
    void writeTo(OpenSong& own, const Place&, const ThenIfSaved&, bool isSaveAs);
    void noteSaved(const juce::File& song);
    void exportSoundAs(const ExportChoices&, const SongState&);
    void exportMidi(const SongState&);
    void startExport(const Export&);
    void choosePlaceFor(const Export&);
    void exportTo(const Place&, const Export&);
    void exportEnded();
    FailedSave whenFailed(OpenSong& own, const SaveEnd&, const Place&, const ThenIfSaved&, bool isSaveAs);
    void askAfterFailedSave(const FailedSave&);
    void askAboutFailed(const FailedSave&, Question, std::vector<Then> then);
    void askAboutNameIsTaken(const FailedSave&, bool afterUnreadable = false);
    void askAboutReplacing(const OpenSong& own, const Place&, Then replaceIt, Then elsewhere, Then cancel);
    // Tells the person which files a save has left, and only then lets the keeper forget them.
    void showFilesLeft(OpenSong& own, const SaveEnd&, const Then& then = {});
    void tellAboutOldSong(const OpenSong& own, const SaveEnd&, const Then& then);
    void warnAboutLostParts(OpenSong& own, const Then& goOn, const Then& cancel);
    void lookForChosenFolders();
    void tellWhichAreGone();
    void finishInChosen(OtherFiles&, ChosenFolder&);
    void tellWhereNewOnesGo(const ChosenFolder&);
    // Calls it when the app knows whether the chosen folder is there, or when its drive takes too long to say so.
    void lookBeforeUse(ChosenFolder&, const Then&);
    void tellItWaitsForFolder();
    void folderHasAnswered();
    void openFolderWindow(ChosenFolder&);
    void tryFolder(ChosenFolder&, const juce::File&);
    void windowHasClosed();
    void chooseName(const NameToSuggest&, std::function<void(const std::optional<Place>&)> then);
    void openNameWindow(const NameToSuggest&, std::function<void(const std::optional<Place>&)> then);
    void chooseWithPlace(const NameToSuggest&, std::function<void(const std::optional<Place>&)> then, const Place&,
                         bool afterUnreadable = false);
    // Finds out what is in the file now. That is what the person agrees to replace, and nothing that comes later.
    void lookInto(const juce::File&, std::function<void(const Place&)> then);
    void makeSongsFolder(const Then&);
    void finishLook();

    void askToDeleteSong(OpenSong& own, const juce::File&, const juce::String& alsoSay);
    void askToDeleteVersions(OpenSong& own, const juce::String& title, const std::vector<juce::File>&,
                             const juce::String& alsoSay);
    // The files as they are now, and whether there is a spare copy of one of them. Then it asks about those that can.
    using DeleteQuestion = std::function<Question(const std::vector<FileStep>&, bool hasCopy)>;
    void askToDelete(OpenSong& own, const std::vector<juce::File>&, const DeleteQuestion&, const ThenChanged&);
    void tellWhyNotDeleted(const SeveralFilesEnd&); // Of a single file.
    void deleteAsAsked(OpenSong& own, const FileStep&, const FileThen&, const SeveralFilesParts::Tried&);
    void moveFile(OpenSong& own, const FileStep&, const SeveralFilesParts::Tried&);
    void tellWhyNotMoved(const SeveralFilesEnd&);
    void changeFiles(const FileWork&, const std::vector<FileStep>& doneBefore = {});
    void changeThese(const FileWork&, const std::vector<FileStep>& doneBefore);
    void filesChanged(const FileWork&, SeveralFilesEnd);
    void finishChangingFile();

    void askAboutNextCopy();
    void recover(const LeftCopy&);
    // A song whose file is open in the other place comes back without a file, so Save asks for a name. Then whyNot says
    // so.
    void withoutOthersFile(const OpenSong& own, const ReadSong&, const std::shared_ptr<juce::String>& whyNot,
                           const GiveSong&);
    void deleteCopy(const LeftCopy&);

    void stopPlaying();
    juce::String nameForSound() const;
    void changed() { changes.sendChangeMessage(); }
    void filesMayHaveChanged();
    bool isSongsFolderBesideTheApp() const;
    void timerCallback() override;
    void modeChanged() override; // Of the Workspace, also when another song begins to be heard.

    Editor& editor;
    Workspace& workspace;
    juce::PropertySet& settings;
    const AppFolders folders;
    LastFolders lastFolders;
    const std::function<bool(const juce::File&)> moveToRecycleBin;
    const std::function<void(const juce::File&)> waitUntilFree;
    const std::function<void(const juce::File&)> showInFolder;
    const std::function<void()> tidyUp;
    const std::function<std::unique_ptr<SongKeeper>()> makeKeeperForB;
    const BrowsedDisk browsed;
    Disk& disk;
    const bool shipDefaultTemplate;
    std::vector<OtherFiles*> otherFiles;
    std::multimap<const ChosenFolder*, OtherFiles*> inChosen; // Some of them, by where their new files go.

    std::deque<Asked> questions;
    Then afterAllAnswers;
    Then afterExports;
    Then afterLookInto;
    int questionsAsked = 0;
    bool isBusy = false;         // Between two songs, or closing the app.
    bool isClosing = false;      // Only for the second of these, and always together with it.
    bool isChangingFile = false; // Until the keeper knows that a file is gone, or that it has another place.
    bool isMovingSong = false;   // Only for the second of these, and always together with it.
    LatestAnswer findName;
    DriveWait waitForName;
    bool isChoosingFile = false; // In one of the system's windows, or the app looks at the folder for it.
    bool waitsForFolder = false; // For the second of these. Only a message shows it.
    juce::String waitMessage;    // Taken back when there is nothing left to wait for.
    juce::String nameAwaited;    // Of a song that opens, while its drive has not answered.
    DriveWait waitForSong;       // For that answer.
    bool isHeldUp = false;       // Somebody wanted to do something else meanwhile.
    int askedToWait = 0;         // The number of the question about it.
    int songsRead = 0;
    bool readingTemplate = false;
    LatestAnswer lookToOpen; // Nobody has to wait for its thread, so another look can begin before it ends.
    int filesToLookInto = 0;
    int exportsRunning = 0;
    std::vector<Then> afterChangingFile;
    std::optional<FileToOpen> waitingToOpen;
    std::optional<WhichSong> waitingToShow;
    int openedFiles = 0;
    int openedSongs = 0;
    int changedFiles = 0;
    std::vector<LeftCopy> leftCopies;
    bool isStarting = false; // Until every recovery copy was asked about.
    bool lookingForLeftCopies = false; // Until the keeper answers its first look for recovery copies.
    bool isPuttingSong = false;
    int looksForFile = 0;
    SavedPlaces savedPlaces;
    bool arePlacesNoted = true;
    int ticksOfLook = 0;
    bool looksForLong = false;

    // Last, so that they go first. No answer arrives after that.
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    ChosenFolder forSongs, forExports, forSounds, forPresets;
    BackgroundWork noting; // Of its own, so that Open and the rest do not wait for a drive that does not answer.
    BackgroundWork background;
    SpareSongs spare;
    ExportSaver smallFiles; // Pictures and MIDI, which take no time to speak of.
    std::unique_ptr<FileWindows> windows;
    std::unique_ptr<SoundExport> sound;
    OpenSong songA;
    std::unique_ptr<OpenSong> songB; // Once it is there, it stays, because answers can still come for it.
    std::unique_ptr<SongAside> aside; // The one that is not in view. It is there as long as songB.
    bool isBOpen = false;
    OpenSong* inView = &songA;
    const OpenSong* busyWith = &songA; // Only counts while isBusy.
    std::optional<WhichSong> toldPlaying;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongDesk)
};

} // namespace iconsequence
#endif
