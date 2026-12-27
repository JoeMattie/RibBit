#pragma once

#include "AppFolders.h"
#include "export/render/HeardSong.h"
#include "songfile/storage/SongKeeper.h"
#include "songfile/storage/SongsAtStart.h"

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
    // Only before an export as sound. The box shows them, and what the person picks goes in here.
    std::shared_ptr<ExportOffer> exportOffer = nullptr;
};

// Asks the person something. There is one thing to do for each answer, or none.
using Ask = std::function<void(Question, std::vector<std::function<void()>>)>;

// Every question and message about song files. The words are here and nowhere else.
//
// SongDesk gives the answers their meaning by their place, so the comments list them in order.
namespace questions {

juce::String quoted(const juce::String&);

// Save, Don't save, Cancel
Question saveChanges(const juce::String& title);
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
// The status message for a song saved in the folder of another copy of the app.
juce::String savedElsewhere(const juce::File&, bool isAppBesideItsSongs);
// Save as, Cancel
Question savingLosesParts();

// OK
Question nothingToExport(const Error& why);
// Export, Cancel
Question exportSound(const ExportOffer&);
// The title of the box while an export runs.
juce::String exporting(const juce::String& fileName);
// Such as "Left out: tracks 3 and 5 (muted)." Empty when none are.
juce::String leftOut(const LeftOutTracks&);
// OK, Show in folder
Question exported(const juce::File&, const juce::String& leftOut);
// Keep exporting, Cancel export
Question exportStillRuns(const juce::String& fileName);

// OK
Question couldNotOpen(const juce::String& fileName, const Error&);
// OK. Only for a report that has something to say.
Question openedWithReport(const juce::String& fileName, const ReadReport&);
bool hasSomethingToSay(const ReadReport&);

// Delete, Cancel
Question deleteSong(const juce::String& fileName, bool hasSpareCopy);
// OK
Question songIsGone(const juce::String& fileName);
Question couldNotDelete(const juce::String& fileName);
Question mayBeOpenSong(const juce::File& song);
Question notDeletedDriveIsGone(const juce::File& song);
// The answer was about another file, or about one in another home folder.
Question changedSinceAsked(const juce::String& fileName, bool isThere);

// While a drive takes long. What the app does is one thing, and why it takes long another one.
struct WaitsForDrive {
    juce::String what; // Such as "Deleting Night bus."
    juce::String why;

    bool operator==(const WaitsForDrive&) const = default;
};
WaitsForDrive waitsToDelete(const juce::File& song);
WaitsForDrive waitsToOpen(const juce::File& song);
// OK
Question notOpenedNow(const juce::File& song);
Question songsDriveDoesNotAnswer();
// Other name, Cancel
Question isBeingDeleted(const juce::File& song);
// Other place, Cancel
Question driveDoesNotAnswer();

// Recover, Delete, Later
Question recoverSong(const LeftCopy&);
// OK
Question couldNotRecover(const juce::String& title, const Error&);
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
Question keptOldSong(const SaveEnd&); // Where the file with 8 tracks is now.
// OK. For a save that was not finished when the person heard about it.
Question saveEndedLater(const SaveEnd&);

// The person's own sounds. All of them have only OK, except for the last one.
Question soundsNotRead(const Error&);
Question soundsNotOpened(const juce::StringArray& filesAndReasons);
Question soundNotSaved(const juce::String& name, const Error&);
Question soundGotOtherName(const juce::String& name, const juce::String& newName);
Question soundNotRenamed(const juce::String& name, const Error&);
Question soundNotDeleted(const juce::String& name, const Error&);
Question oldSoundStays(const juce::String& oldName, const juce::String& newName);
// Try again, Cancel, Close anyway
Question soundsWouldBeLost(const juce::StringArray& names, const Error& why);

} // namespace questions

} // namespace iconsequence
