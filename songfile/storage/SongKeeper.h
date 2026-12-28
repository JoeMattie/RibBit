#pragma once

#include "core/model/Song.h"
#include "core/support/Result.h"
#include "songfile/format/ReadReport.h"
#include "songfile/format/SoundRules.h"
#include "songfile/storage/FolderNames.h"
#include "songfile/storage/SafeSave.h"
#include "songfile/storage/WhichSong.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace iconsequence {

struct SongFolder;

/// A song as Editor::snapshot() gives it out. Undo and redo bring back the same one.
using SongState = std::shared_ptr<const Song>;

/// Where the open song came from. A new song has an empty one.
struct SongOrigin {
    std::filesystem::path file;
    std::optional<Checksum> content; ///< What was in the file then.
    bool keepOriginal = false;       ///< Of ReadReport::keepOriginalSong(). The file must stay as it is.
    std::filesystem::path protectedFile; ///< The file that must not be replaced, when it is known.
    bool originalUnknown = false; ///< Nobody knows which file the song came from, so no file may be replaced.
    bool trackLockWasSwitched = false; ///< Instrument Track Lock Mode, since the song's own file was written.
    std::shared_ptr<SongFolder> recoveredIn; ///< Where its recovery copy is, for a song that was recovered.
};

struct ReadSong {
    Song song;
    ReadReport report;
    SongOrigin origin;
    /// False when the drive with its file takes no saves. Nobody has looked for a song that was recovered.
    bool canBeSavedThere = true;
};

/// An unsaved song from a run of the app that did not end well.
struct LeftCopy {
    std::string title;
    std::int64_t secondsSince1970 = 0; ///< When the copy was made.
    /// The file that the song is suggested to go to. Empty when the song never had one, or when the app does not know
    /// which one it is now.
    std::filesystem::path original;
    /// When that file was changed last. Nothing when it is not there, or when the app cannot read its time just now.
    std::optional<std::filesystem::file_time_type> originalSaved;

    std::filesystem::path copy; // The rest is for the SongKeeper.
    bool keepOriginal = false;
    std::filesystem::path protectedFile; ///< The file that must not be replaced, when it is known.
    bool originalUnknown = false; ///< Nobody knows which file the song came from, so no file may be replaced.
    bool trackLockWasSwitched = false; ///< Instrument Track Lock Mode, since the song's own file was written.
    WhichSong openAs = WhichSong::a;
    bool otherWorkStays = false; ///< Something else in its folder cannot be read just now, and must not be touched.
    std::uint64_t number = 0;
    std::shared_ptr<SongFolder> folder;
};

/// What Save has to do for the open song.
enum class NextSave {
    goesAhead,     ///< Straight over the song's own file.
    asksToReplace, ///< Into its own file, once the person has agreed to that, because the song was recovered.
    asksForName    ///< It has no file yet, or its file must stay as it is.
};

/// The file that the person agreed to replace, as contentNow() found it when they did. Empty when they agreed to none:
/// then the name must be free. If something else has the name when it is the save's turn, that stays, and the save ends
/// with nameIsTaken. The song's own file needs no agreement, as long as nothing else has changed it.
using Agreed = std::optional<Checksum>;

/// The song as it was when somebody chose to export it.
struct SongToExport {
    SongState song;
    std::filesystem::path original; ///< The newer or damaged file that it came from, if it did. That one stays as it is.
    bool originalUnknown = false;   ///< Nobody knows which file it came from, so no file may be replaced.
};

/// Something the person should hear about although they did not ask. Each is told once while the app runs.
struct KeeperTrouble {
    enum class Kind {
        noCopies,        ///< Recovery copies cannot be written. A crash would now lose unsaved work.
        saveNotFinished, ///< The end of a save is not known, or it could not tidy up. It is tried again and again. This
                         ///< also comes after a save that has just been answered with finished == false.
        filesLeft,       ///< An earlier save has ended now or was given up, and files of it stay next to its own file.
                         ///< Say where they are, and then call filesWereShown().
        workNotReadable  ///< An earlier run may have left unsaved work in this place, and the app cannot read it just now.
                         ///< It stays, and every start tells it again until it can be read or is gone.
    };

    Kind kind;
    Error error;
    SaveEnd save;             ///< Its leftThere says where the files are, or for workNotReadable the file or folder. Not
                              ///< for noCopies.
    std::uint64_t number = 0; ///< For giveUp().
};

/// Keeps the open song safe while a person works on it: saves it, writes recovery copies, and knows when the dot for
/// unsaved changes shows. This is "Saving while you keep editing" and "Recovery copies" in
/// docs/spec/saving-and-export.md.
///
/// Use it from the screen's thread only. File work is done on other threads. Each answer comes once, on the screen's
/// thread, and never before the call that asked for it has returned. onChange can come during a call. Do not destroy
/// the keeper from inside an answer, onChange or onTrouble.
///
/// To open a song: whenNoSaveRuns(), ask when the dot shows, read(), after Don't save dropCopies(), open it in the
/// editor, songOpened(). So a file that does not open costs nobody their recovery copy.
class SongKeeper {
public:
    virtual ~SongKeeper() = default;

    /// Call it about once a second. This is when recovery copies are written and unfinished saves tried again.
    virtual void tick() = 0;

    // What the screen shows

    virtual bool hasUnsavedChanges() const = 0; ///< The dot.
    virtual bool isSaving() const = 0;
    /// Whether nobody knows yet how this save ended, which was answered with finished == false. After that, file() says
    /// whether a Save as has worked.
    virtual bool isStillTrying(const SaveEnd& save) const = 0;
    virtual std::filesystem::path file() const = 0; ///< Of the open song, or empty.
    virtual NextSave nextSave() const = 0;
    /// The song as its file has to have it, for what only the app knows at that moment. See Song::origins. It may change
    /// nothing that == compares. The keeper asks on the screen's thread, right before each file that it writes.
    std::function<SongState(const SongState&)> asWritten;
    std::function<void()> onChange; ///< One of these has changed.
    std::function<void(const KeeperTrouble&)> onTrouble;

    // The open song

    /// After every change, undo and redo.
    virtual void songChanged(SongState song) = 0;
    /// Another song has taken its place. Recovery copies of the old song that are still there do not matter for the
    /// dot of this one, so this is also right after Close anyway. They are removed as soon as that works.
    virtual void songOpened(SongState song, SongOrigin origin) = 0;

    virtual void read(const std::filesystem::path& file, std::function<void(Result<ReadSong>)> then) = 0;
    /// Saves the song as it is now. Once it is saved, this is its file. A newer or damaged file that the song came from
    /// is refused under every name, whatever the person agreed to, with ErrorKind::refused. So is the one that was
    /// brought over from it into the home folder.
    virtual void save(const std::filesystem::path& file, Agreed agreed, std::function<void(const SaveEnd&)> then) = 0;
    /// Gives the open song's file another name, in the same folder or in another one on the same drive, and nothing
    /// else: what is in the file stays, and so do the dot and the recovery copy of what is not saved. No other file is
    /// ever replaced. It is refused while the song has no file, or one that must stay as it is, as long as a save of it
    /// is not finished, and when something else has changed the file.
    ///
    /// The song itself stays as it is, too. So its title can say something else than the new name.
    virtual void renameFile(const std::filesystem::path& newFile, std::function<void(const RenameEnd&)> then) = 0;
    /// Gives any song's file another place on the same drive, in one step of the disk. No other file is ever replaced,
    /// and nothing is copied to another drive. Whenever the app stops, the file is whole in one of the two places. A
    /// link stays where it is, because the file that it leads to would go.
    ///
    /// The open song goes along with everything that belongs to it: its unsaved changes with the dot, its recovery
    /// copy, and whether its file must stay as it is. So this also moves a file that renameFile() refuses.
    virtual void moveFile(const std::filesystem::path& file, const std::filesystem::path& newFile,
                          std::function<void(const RenameEnd&)> then) = 0;
    /// Saves the song as it is now into its own file, as save() does, and then does renameFile(). It writes the title
    /// that the song has: whoever wants the title to be the new name gives the song that title before this, with
    /// songChanged().
    ///
    /// Without the save, nothing is renamed. When only the second step does not work, the song is saved under its old
    /// name, and `rename` says why.
    void rename(const std::filesystem::path& newFile, Agreed agreed,
                std::function<void(const SaveEnd& save, const RenameEnd& rename)> then);
    /// The open song as it is now. Take it when an export starts, and keep it for Try again: by then, another song may be
    /// open.
    virtual SongToExport songToExport() const = 0;
    /// For Export project file. It changes neither file() nor the dot, and refuses the open song's own file, too.
    virtual void saveCopy(const SongToExport& song, const std::filesystem::path& file, Agreed agreed,
                          std::function<void(const SaveEnd&)> then) = 0;
    /// Looks where the file of a recovered song is now. If it was brought over into the home folder of this copy of the
    /// app, the song belongs to the file there from now on. If the file there is not there any more under its name, the
    /// song has no file, and Save asks for a name. All files stay as they are, and so does the dot. For a song that was
    /// not recovered, or has been saved since then, this changes nothing.
    ///
    /// Call it after songOpened(), whenever songs were brought over, and each time before such a song replaces its file.
    /// isKnown is false while something cannot be read, or while a save of the song runs. Then it may not replace one.
    virtual void findFile(std::function<void(bool isKnown)> then) = 0;
    /// Only when no save runs, and after a deleted file has been looked up, the dot says whether to ask before the song
    /// is closed.
    virtual void whenNoSaveRuns(std::function<void()> then) = 0;
    /// After Don't save. When the copies are not gone, the song stays open and its copies go on, until songOpened().
    virtual void dropCopies(std::function<void(bool gone)> then) = 0;
    /// Stops trying to finish a save. Its files stay where they are, and filesLeft comes to say where that is. When
    /// it cannot give up yet, the app goes on trying quietly and tells nothing.
    virtual void giveUp(std::uint64_t save) = 0;
    /// The person has seen where the files of this save are, from its answer or from filesLeft. Until you say so, the
    /// next start tells it again. For a save that left no files or is not finished, this does nothing.
    virtual void filesWereShown(const SaveEnd& save) = 0;
    /// The person has deleted this file in the list. If it is the open song's, the dot comes back. `then` is called once
    /// the dot is right, whichever file it was.
    virtual void fileWasDeleted(const std::filesystem::path& file, std::function<void()> then) = 0;

    // After a crash

    /// Looks for songs that earlier runs left behind. Call it once, at the start.
    virtual void findLeftCopies(std::function<void(std::vector<LeftCopy>)> then) = 0;
    /// Give the origin to songOpened(). The copy stays until the song is saved or dropped.
    virtual void recover(const LeftCopy& copy, std::function<void(Result<ReadSong>)> then) = 0;
    virtual void deleteCopy(const LeftCopy& copy, std::function<void(bool gone)> then) = 0;
};

/// The real one, with two threads of its own. The folder is the app's private one for recovery copies. runOnScreen is
/// called on any of the three threads. It must do what it is given later on the screen's thread, one after the other,
/// and never at once. Going away waits until all file work is done. For the home and the user see KeeperParts.
std::unique_ptr<SongKeeper> makeSongKeeper(const std::filesystem::path& folder, SoundRules rules,
                                           std::function<void(std::function<void()>)> runOnScreen,
                                           const std::filesystem::path& home = {}, const UserFolders& user = {},
                                           Disk& disk = realDisk(), WhichSong openAs = WhichSong::a);

/// Whether this file is no song of its own, but belongs to a save of a keeper with this folder that is not finished.
/// Not for the screen's thread, because it can read files.
bool belongsToSave(Disk& disk, const std::filesystem::path& folder, const std::filesystem::path& file);

} // namespace iconsequence
