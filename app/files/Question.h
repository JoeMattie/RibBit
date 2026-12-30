#pragma once

#include "../synth/OwnPresets.h"
#include "AppFolders.h"
#include "export/render/HeardSong.h"
#include "songfile/storage/SeveralFiles.h"
#include "songfile/storage/SongKeeper.h"
#include "songfile/storage/SongsAtStart.h"
#include "synth/mix/LufsMeter.h"

namespace iconsequence {

struct ExportOffer;

// Something to tell the person, with one to three answers to choose from.
struct Question {
    struct Answer {
        juce::String label;
        bool losesSomething = false; // Then it has a warning on it, and it never gets the focus by itself.
        juce::String askAgain = {};  // The first press only shows this in place of the label. The next one counts.
    };

    juce::String title;
    juce::String text;
    juce::StringArray lines; // A list that can be long, such as everything that was repaired.
    std::vector<Answer> answers;
    int escape = 0; // Which answer the Escape key gives. Always one that changes nothing.
    // Only before an export as sound or as MIDI. The box shows them, and what the person picks goes in here.
    std::shared_ptr<ExportOffer> exportOffer = nullptr;

    // Whether it only has to be read. What such a message offers besides OK, such as Show in folder, is not needed.
    bool isMessage() const { return answers.at(static_cast<size_t>(escape)).label == "OK"; }
};

// Asks the person something. There is one thing to do for each answer, or none.
using Ask = std::function<void(Question, std::vector<std::function<void()>>)>;

// Every question and message about song files. The words are here and nowhere else.
//
// SongDesk gives the answers their meaning by their place, so the comments list them in order.
namespace questions {

juce::String quoted(const juce::String&);
// Not a question. It stands in one that was in front when somebody wanted to close the app.
juce::String closingWaits();
juce::String letterOf(WhichSong); // As on the buttons.
// Why `it` stays as it is. Without an answer from its drive, nobody can say whether it is the same file, and isCertain
// is false.
juce::String isOpenIn(const juce::String& it, WhichSong place, bool isCertain);
// The question with this song in it, unless its title says it already. For two open songs, `song` has its place.
Question about(const juce::String& song, Question);

// Save, Don't save, Cancel
Question saveChanges(const juce::String& title);
// Save and open, Lose changes, Cancel
Question losesChangesByOpening(const juce::String& title, const juce::String& songToOpen);
// Try again, Cancel, Close anyway
Question copyStaysBehind();

// Save as, Replace, Cancel
Question fileChangedOnDisk(const juce::String& fileName);
// Replace, Other name, Cancel
Question nameIsTaken(const juce::String& fileName);
// Save as, Cancel
Question fileIsReadOnly(const juce::String& fileName);
// Other place, Cancel. For whatever would go wrong again in the same place.
Question cannotSaveThere(const Error&);
// Try again, Other place, Cancel
Question couldNotSave(const juce::String& fileName, const Error&);
// Try again, Other name, Cancel
Question couldNotReplace(const juce::String& fileName);
// Save as, Replace, Cancel
Question replaceWithRecovered(const juce::String& fileName);
// Switch on, Cancel. The song has notes, and this many of them get another instrument.
Question switchTrackLockOn(int changedNotes);

// The status message for a song saved in the folder of another copy of the app.
juce::String savedElsewhere(const juce::File&, bool isAppBesideItsSongs);
// Save as, Cancel
Question savingLosesParts();

// OK
Question nothingToExport(const Error& why);
struct GoneFolder {
    juce::String files; // That go there, such as "exports".
    juce::File chosen, usual;
};
// Try again, OK. At least one of them.
Question foldersAreGone(const std::vector<GoneFolder>&);
// Other folder, Cancel
Question folderNotUsed(const juce::File&, const juce::String& why);
// Export, Cancel
Question exportSong(const ExportOffer&);
// The title of the box while an export runs.
juce::String exporting(const juce::String& fileName);
// Such as "Left out: tracks 3 and 5 (muted)." Empty when none are.
juce::String leftOut(const LeftOutTracks&);
// OK, Show in folder
Question exported(const juce::File&, const juce::String& leftOut, std::optional<ExportLoudness> loudness = std::nullopt);
Question midiExported(const juce::File&, const juce::String& leftOut, int tracksInFile);
Question pictureSaved(const juce::File&);
// Keep exporting, Cancel export
Question exportStillRuns(const juce::String& fileName);

// OK. Of two open songs, it says which one stays.
Question couldNotOpen(const juce::String& fileName, const Error&, const juce::String& openSong = {});
// OK, Show A or Show B.
Question alreadyOpen(const juce::String& fileName, WhichSong place, bool isCertain);
// Keep waiting, Do not open. For a song that is on its way into one of two places, and whose drive says nothing.
Question driveDoesNotAnswer(const juce::String& fileName, WhichSong place);
// OK. Only for a report that has something to say.
Question openedWithReport(const juce::String& fileName, const ReadReport&);
Question openedFromUnsafeDrive(const juce::String& fileName);
bool hasSomethingToSay(const ReadReport&);

// Delete, Cancel
Question deleteSong(const juce::String& fileName, bool hasSpareCopy);
// OK
Question songIsGone(const juce::String& fileName);
Question couldNotDelete(const juce::String& fileName);
// The answer was about another file, or about one in another home folder.
Question changedSinceAsked(const juce::String& fileName, bool isThere);
Question notDeleted(const juce::String& fileName, const Error&);
Question notMoved(const juce::String& fileName, const Error&);

// Several versions of a song. Delete, Cancel
Question deleteVersions(const juce::String& title, const juce::StringArray& fileNames, bool hasSpareCopy);
// Try again, OK. Or only OK, when nothing of it can be tried again. `where` is where the others are now, such as "in
// Drafts" or "renamed".
Question versionsStayed(const SeveralFilesEnd&, const juce::String& where, bool canTryAgain);
juce::String inRecycleBin(); // These words, as the system calls it.
// OK. Nothing was begun.
Question notDeletedWithoutFolder(const juce::String& name); // Of a file, or the title of several versions.
Question versionsNotRenamed(const FileThatStays& inTheWay);
Question versionsAreThere(const juce::String& title);
// OK. `why` is about the song that is open in the other place.
Question notRenamedHere(const juce::String& title, bool hasVersions, const juce::String& why);

// Recover, Delete, Later
Question recoverSong(const LeftCopy&);
// OK
Question couldNotRecover(const juce::String& title, const Error&);
// OK. For a song whose file is open in the other place, or may be. The title says where the song is, isOpenIn() says
// why.
Question cameBackWithoutFile(const juce::String& song, const juce::String& whyNot);
// Try again, Later
Question copyNotDeleted();

// Songs whose folder is gone. Bring back, Delete the copies (asks again), Later
Question bringBackSongs(const SongsToBringBack&, const AppFolders&);
juce::String areBack(const SongsToBringBack&); // Not a question, but the same words.
// OK
Question noRoomForCopies();
// Try again, Later
Question copiesNotDeleted(const SongsToBringBack&, DiskResult why);
// OK. For songs that have another name now.
Question songsAreBack(const SongsToBringBack&, const BroughtOver&, const AppFolders&);
// Try again, Later
Question songsNotBack(const BroughtOver&);

// Songs in the folder of another copy of the app. Bring over, Leave them there, Later
Question bringOverSongs(const SongsElsewhere&, const AppFolders&);
juce::String areOver(size_t files, const SongsElsewhere&); // Not a question.
// OK. For songs that came without asking, or that have another name now.
Question songsAreOver(const SongsElsewhere&, const BroughtOver&, const AppFolders&);
// Try again, Leave them there, Later
Question songsNotOver(const HomeOfSongs& from, const std::vector<NotBrought>&, std::optional<DiskResult> stoppedBy);
Question listNotRead(const NotBrought&);
// OK
Question songsStayThere(const HomeOfSongs& from);
Question answerNotNoted(DiskResult why);
Question songsWereNeverRead(const GoneUnread&);

// Where the songs are, and why. All of them have only OK.
Question startedInsideZip(const AppFolders&);
Question startedAsAdministrator(const AppFolders&);
Question songsAreInDocuments(WhyDocuments, const AppFolders&); // For the other reasons.
Question cannotWriteBesideTheApp(const AppFolders&);

// OK, and for a save that is not finished: Keep trying, Give up
Question trouble(const KeeperTrouble&);
// OK. For files that a save has left. Once it was read, tell the SongKeeper or the FileSaver.
Question filesLeft(const SaveEnd&);
// Overwrite, Cancel. The remark is about what is in that file now, and can be empty.
Question overwriteSong(const juce::String& other, const juce::String& openSong, const juce::String& remark);
Question songNotRenamed(const juce::String& title, const Error&); // It is saved under its old name.
Question nextVersionTooLong(const juce::String& title);
Question keptOldSong(const SaveEnd&); // Where the song as it was is now, and why it was kept.
// OK. For a save that was not finished when the person heard about it.
Question saveEndedLater(const SaveEnd&);

// The person's own sounds, or presets for effects. All of them have only OK, except for the last one.
Question soundsNotRead(const Error&, const OwnWords& = wordsForSounds);
Question soundsNotOpened(const juce::StringArray& filesAndReasons, const OwnWords& = wordsForSounds);
Question soundNotSaved(const juce::String& name, const Error&, const OwnWords& = wordsForSounds);
Question soundNotSavedOver(const juce::String& name, const Error&,
                           const OwnWords& = wordsForSounds); // The instrument still has the change.
Question soundGotOtherName(const juce::String& name, const juce::String& newName, const OwnWords& = wordsForSounds);
Question soundNotRenamed(const OwnPresetId&, const Error&, const OwnWords& = wordsForSounds);
Question soundNotMoved(const OwnPresetId&, const std::string& folder, const Error&, const OwnWords& = wordsForSounds);
Question folderNotMade(const juce::String& name, const Error&);
Question folderNotRenamed(const juce::String& name, const Error&);
Question folderNotDeleted(const juce::String& name, const Error&, const OwnWords& = wordsForSounds);
// Of a folder that somebody has renamed or deleted, and the first reason.
Question soundsStay(const juce::String& folder, const juce::StringArray& names, const Error&,
                    const OwnWords& = wordsForSounds);
Question soundNotDeleted(const OwnPresetId&, const Error&, const OwnWords& = wordsForSounds);
Question oldSoundStays(const juce::String& oldName, const juce::String& newName, const OwnWords& = wordsForSounds);
// Try again, Cancel, Close anyway
Question soundsWouldBeLost(const juce::StringArray& names, const Error& why, const OwnWords& = wordsForSounds);

// The person's own skins. All of them have only OK.
Question skinNotSaved(const juce::String& name, const Error&);
Question skinGotOtherName(const juce::String& name, const juce::String& newName); // Another skin has the first one.
Question skinGotNewFile(const juce::String& name, const juce::String& newName);   // The old file is gone.
Question oldFileOfSkinStays(const juce::String& name, const juce::String& newName);
Question skinNotRenamed(const juce::String& name, const Error&);
Question skinNotDeleted(const juce::String& name, const Error&);
Question skinNotOpened(const juce::String& fileName, const Error&);
Question oldSkinStays(const juce::String& oldName, const juce::String& newName);
Question sameSkinStays(const juce::String& name, const std::filesystem::path& folder);

// OK. The address is there to copy.
Question manualNotOpened(const juce::String& address, bool isInNetwork);

} // namespace questions

} // namespace iconsequence
