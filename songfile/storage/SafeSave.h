#pragma once

#include "core/support/Result.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/SaveEnd.h"
#include "songfile/storage/SaveNote.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <set>
#include <span>
#include <vector>

namespace iconsequence {

/// Which file may be replaced. Anything else that has the name stays, and the person is asked again. A free name needs
/// neither of these.
struct MayReplace {
    std::optional<Checksum> known = {};  ///< The song or sound that they opened from there or saved there.
    std::optional<Checksum> agreed = {}; ///< What contentNow() found there when they said yes to replacing it.
    /// Set when the save's caller looked at the file before saving. Then only `lookedContent` may be replaced; when
    /// that is empty, only a free name may be used. `known` and `agreed` still choose the words for a refusal.
    bool looked = false;
    std::optional<Checksum> lookedContent = {};
};

/// Takes the next part of a new file. Pass its Error on.
using WriteBytes = std::function<Status(std::span<const std::byte> bytes)>;

/// One file to write: a song, a sound or an export.
struct FileToSave {
    std::filesystem::path target;
    MayReplace mayReplace;
    /// Writes the whole file from beginning to end. It is called once. After an Error from it nothing is saved.
    std::function<Status(const WriteBytes& write)> write;
    std::uint64_t expectedBytes = 0;    ///< When it is known, for the message about a full drive.
    std::function<bool()> shouldCancel; ///< It can be left out. Once the file gets its name, this is not asked again.
    /// For Save and Save as only: the newest recovery copy when the song was copied for this save. Without it, no
    /// recovery copies are dropped.
    std::optional<std::uint64_t> newestCopy = {};
};

/// Saves files so that the last complete one is never lost, whenever the app stops or the disk fails. This is
/// "Saving a file" in docs/spec/saving-and-export.md. File work can be slow: use another thread than the
/// screen's and the sound's. Use one of these from one thread at a time.
class SafeSave {
public:
    /// No other SafeSave may use the same folder for notes. It is made when it is needed.
    ///
    /// The home folder gets its mark before the first save in it, if it has none. Without one, the next start could
    /// take another stick with the same letter for this one.
    SafeSave(Disk& usedDisk, std::filesystem::path folderForNotes, std::filesystem::path homeOfSongs = {});

    /// Looks how every save ended that is not finished, and tidies up. Call it at the start, before the recovery
    /// copies are looked at, before each save, and every 10 seconds while something is not finished. Nothing comes back
    /// when the app cannot look which saves there are: then nobody knows more than before.
    std::optional<std::vector<SaveEnd>> settle();

    /// Earlier saves that still cannot finish do not stop this one.
    SaveEnd save(const FileToSave& file);

    /// Gives a file with this content another name, in the same folder or in another one on the same drive. It never
    /// replaces anything. A link goes on leading to the old name.
    ///
    /// Without a content, it does the same with any file, also with a read-only one. What is in that is looked at only
    /// afterwards, and not at all when the file is only in the cloud.
    ///
    /// This is one step of the disk, so that the file is complete under one of the two names whenever the app stops. It
    /// has no note of its own. As long as there is one of a save of this file, that save could put an older state back
    /// under the old name, and the file is not renamed.
    ///
    /// rightBefore is called when nothing is in the way any more, with the two names as the disk gets them. When it says
    /// no, because the app cannot write in its own folder, the file keeps its name.
    RenameEnd rename(const std::filesystem::path& file, const std::filesystem::path& newFile,
                     const std::optional<Checksum>& content,
                     const std::function<bool(const std::filesystem::path& from, const std::filesystem::path& to)>&
                         rightBefore = {});

    /// Leaves an unfinished save alone from now on, and says which files of it are there. The note stays until
    /// forgetSave(). Nothing comes back when it cannot give up yet, because the note cannot be read or the recovery
    /// copies cannot be dropped: then it goes on trying, without asking the person again while the app runs.
    std::optional<SaveEnd> giveUp(const SaveEnd& save);

    /// The number of the newest note so far, in the folders of others too. When the app cannot look into one of them, a
    /// number that is higher than any in there.
    std::uint64_t newestNote();

    /// Drops the recovery copies up to this number, because their song is in this file. Says whether they are gone.
    std::function<bool(std::uint64_t newestCopy, const std::filesystem::path& file)> dropCopies;

    /// The folders for notes of other copies of the app, running or killed. A save gets a higher number than all in
    /// them, and an older one waits for a newer one that has put the same file aside. Nothing comes back when the app
    /// cannot look.
    std::function<std::optional<std::vector<std::filesystem::path>>()> otherNotes;

private:
    struct OpenNote {
        std::uint64_t number;
        SaveNote note;
        std::string drive = {}; ///< The number of the one that the folder was on before anybody looked into it.
        bool isRunning = false; ///< Its save goes on right now, so whoever asked for it can write the same once more.
    };
    /// What a name stands for now.
    struct Content {
        enum class Kind { nothing, file, somethingElse, notReadable };

        Kind kind = Kind::nothing;
        Checksum checksum = {};
        DiskResult trouble = DiskResult::done;

        bool is(const std::optional<Checksum>& other) const { return kind == Kind::file && other == checksum; }
    };

    using MaybeProblem = std::optional<SaveProblem>;

    MaybeProblem whyNotRename(const std::filesystem::path& from, const std::filesystem::path& to,
                              const std::optional<Checksum>& content);
    MaybeProblem whyNotThisFile(const std::filesystem::path& file, const std::optional<Checksum>& content);
    std::optional<bool> hasNoteAbout(const std::filesystem::path& file);
    void noteHome(SaveNote& note);
    void finishEarlier(const std::filesystem::path& target, const Content& there);
    OpenNote openNote(std::uint64_t number, SaveNote note);
    bool isOnSameDrive(const OpenNote& open);
    DiskResult start(OpenNote& open);
    MaybeProblem write(const FileToSave& file, OpenNote& open);
    MaybeProblem writeAndCheck(const FileToSave& file, OpenNote& open, NewFile& temporary);
    MaybeProblem swap(const SaveNote& note, const MayReplace& mayReplace);
    std::filesystem::path newFileOf(const SaveNote& note);
    DiskResult removeNewFile(const OpenNote& open, SaveEnd& end);

    bool isOnOtherStick(const SaveNote& note);
    SaveEnd settle(OpenNote& open);
    /// What became of the content that a note calls saved.
    enum class Since { stillThere, mayGo, gone, neverSaved, nobodyKnows };
    Since sinceSaved(const SaveNote& note);
    SaveEnd finishSaved(OpenNote& open, Since since);
    bool isPutAside(const SaveNote& note);
    SaveEnd useNewFile(OpenNote& open, bool nameIsFree);
    std::optional<std::vector<std::filesystem::path>> filesThere(const SaveNote& note);
    std::optional<bool> haveSameData(const SaveNote& note);
    std::filesystem::path newestOf(const SaveNote& note, const std::vector<std::filesystem::path>& files);
    SaveEnd leaveAll(const OpenNote& open);
    DiskResult giveName(const OpenNote& open, const std::filesystem::path& file);
    SaveEnd takeBack(const OpenNote& open, const Content& own);
    /// Which of two saves that have put the same file aside is the later one.
    enum class Later { other, ours, nobodyKnows, cannotLook };
    Later laterOf(const SaveNote& other, const SaveNote& ours);
    std::optional<std::vector<std::filesystem::path>> backupsToKeep(const OpenNote& open);
    DiskResult keep(const std::filesystem::path& backup, const SaveNote& note);
    std::optional<std::vector<std::filesystem::path>> keptBy(const SaveNote& note);
    SaveEnd withoutNote(const OpenNote& open, SaveEnd end);
    SaveEnd endOf(const OpenNote& open) const;
    SaveEnd notFinished(const OpenNote& open, DiskResult reason);

    std::filesystem::path pathOfNote(std::uint64_t number) const;
    Content contentOf(const std::filesystem::path& path);
    std::optional<bool> canSpareFiles(const OpenNote& open);
    DiskResult removeOurs(const OpenNote& open, const std::filesystem::path& path,
                          const std::optional<Checksum>& content, SaveEnd& end);
    void leave(const std::filesystem::path& path, SaveEnd& end);
    DiskResult removeEmptyNames(const SaveNote& note);

    Disk& disk;
    std::filesystem::path notes;
    std::filesystem::path ownHome;
    std::uint64_t newestNumber = 0;
    std::set<std::uint64_t> givenUp;
    std::vector<SaveEnd> finishedMeanwhile; ///< The next settle() tells them.
};

/// The file with this name as it is now, for MayReplace. Look before you ask the person, or right after the system's own
/// window has asked. Empty when there is no such file, and also when it cannot be read: then saving says why.
std::optional<Checksum> contentNow(Disk& disk, const std::filesystem::path& file);

/// Why a file of this size could not be written here, as far as that shows without writing anything. Ask it before
/// long work.
std::optional<SaveProblem> whyNotSave(Disk& disk, const std::filesystem::path& target, std::uint64_t bytes);

// When somebody replaces or deletes a file in the app, the saves that have written this content of it can still have
// notes in these folders, because the app was stopped before it had tidied up.

/// Call it right before that. Then no such save gives the file an older content, whatever happens in between.
void noteThatItIsSaved(Disk& disk, const std::vector<std::filesystem::path>& foldersForNotes,
                       const std::filesystem::path& file, const Checksum& content);
/// Call it only when that has really happened. From then on, nobody is asked about the recovery copies of these saves.
void noteThatItMayGo(Disk& disk, const std::vector<std::filesystem::path>& foldersForNotes,
                     const std::filesystem::path& file, const Checksum& content);

/// Whether this file is only the new one of a save that is not finished, by the notes in these folders. On some drives
/// it has a name like that of a song, so that a person can open it where nobody knows of the save.
bool isNewFileOfSave(Disk& disk, const std::vector<std::filesystem::path>& foldersForNotes,
                     const std::filesystem::path& file);

/// Whether another name in its folder leads to the same data as this file. A stick that was pulled out within a rename
/// can keep both names. Then the data goes with the first of them that is deleted. Nothing when nobody can say.
std::optional<bool> sharesItsData(Disk& disk, const std::filesystem::path& file);
/// Why nobody may delete, move or rename a file for that reason. Ask it before the person has to decide anything, and
/// again right before that. A link can always go.
std::optional<SaveProblem> whyItMustStay(Disk& disk, const std::filesystem::path& file);

/// Deletes only the note of a save, once the person knows where its files are.
Status forgetSave(Disk& disk, const SaveEnd& save);

/// The highest number of a recovery copy in these notes, or 0. Nothing when the app cannot look.
std::optional<std::uint64_t> newestCopyInNotes(Disk& disk, const std::filesystem::path& folderForNotes);

/// Why a file could not be written, for the person.
Error cannotSave(DiskResult reason);
/// The same for the app's own folder, without which nothing can be saved safely.
Error cannotStart(DiskResult reason);

} // namespace iconsequence
