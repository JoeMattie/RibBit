#pragma once

#include "songfile/storage/BringOver.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNote.h"
#include "songfile/storage/GivenUp.h"
#include "songfile/storage/UsedFolders.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence {

/// Copies of songs that are not in their home folder any more, in a place of their own.
struct LostSongs {
    HomeOfSongs home;         ///< Where the songs were.
    std::string mark;         ///< Of that folder.
    std::size_t turn = 0;     ///< When it was used last, as in UsedFolder.
    bool isHomeThere = false; ///< Songs are gone from it, but the folder itself is there.
    /// A date such as 2026-12-25. Empty when the app asks about them.
    std::string missingSince;
    /// In the app's private folder. Those that the app asks about have the note of the lost folder, so BringOver takes
    /// this one for that.
    HomeOfSongs copies;
};

struct SongsToBringBack {
    LostSongs lost;
    /// Those that are not here, with their names from the home folder. None when all have come and an earlier start
    /// could not note that. Then isAgreed is true, so nobody is asked.
    std::vector<FileInFolder> songs;
    SongsElsewhere found;            ///< The same for BringOver. An answer is only about these.
    bool isAgreed = false;           ///< Somebody has said yes at an earlier start, and it was not finished.

    std::vector<std::string> names() const;
};

struct BroughtBack : BroughtOver {
    /// Another running copy of the app has brought them back already, or somebody has deleted the copies there.
    bool anotherWasFirst = false;
    // missing has only songs from the question: those that are not here, and those of which the app cannot tell because
    // nothing can be read any more.
};

/// The newest state of the songs in the home folders of this user, once more in the app's private folder. If many of
/// them are gone, the app can bring them back. This is "Spare copies" in docs/spec/saving-and-export.md.
///
/// The person's own sounds are kept in the same way. What is said about songs here also holds for them.
///
/// The last copy of a song goes only when somebody has deleted the song in the app, has answered that nobody wants the
/// copies, when it has been missing for longestMissing, or when there is no room.
///
/// All of it can take a while. Use it on another thread than the screen's. Other running copies of the app may do the
/// same.
class SpareCopies {
public:
    static constexpr std::uint64_t usualLimit = 100'000'000;
    static constexpr std::chrono::days longestMissing{30};

    /// The folder is a private one that is there for nothing else. The home folder is the one of this copy of the app.
    SpareCopies(Disk& disk, std::filesystem::path folder, HomeOfSongs home, UserFolders user,
                std::uint64_t mostBytes = usualLimit);

    // Set these before anything else.
    /// On such a drive nobody can tell a folder that was deleted from one that is on another stick. So the app takes it
    /// for lost only if a part of it is still there, or if the app itself runs from the same drive.
    std::function<bool(const std::filesystem::path&)> isOnRemovableDrive;
    /// Whether the app could open a file with this name and content. If not, it does not replace a copy.
    std::function<bool(const std::string& name, const std::string& contents)> isWhole;
    /// The date where the person is.
    std::function<std::chrono::sys_days()> today;

    /// Looks which songs are gone from their home folders, and puts their copies aside, where no other song can take
    /// their names. If at least half of the songs or sounds of a folder are gone at once, the app asks about them. If
    /// fewer are gone, somebody has probably deleted them, and the copies only stay for a while.
    ///
    /// Every other function does this too if it comes first, but call this one before somebody can save something.
    void start();
    /// Then ask about one folder after the other, until there is none. Somebody who wants to decide later is asked
    /// again at the next start, and until then not about any other folder: the newest one knows best which songs were
    /// deleted on purpose.
    std::optional<SongsToBringBack> nextToBringBack(const GoOn& goOn = {});
    /// Nothing is replaced. The copies go only when all songs are here. Each one that is not here is in missing, unless
    /// somebody has closed the app.
    BroughtBack bringBack(const SongsToBringBack& songs, const GoOn& goOn = {});
    /// Nobody wants them, and they are not offered again. If this is not done, the app asks again about those that are
    /// still there.
    DiskResult drop(const SongsToBringBack& songs);

    /// Then this makes the copies fit the songs that are in the home folder now. If it is stopped between two songs, the
    /// next start goes on.
    void tidy(const GoOn& goOn = {});

    /// After a song was saved. Files outside the home folder have no copy. Give what was in the file that it replaced.
    /// If the copy is of another state, that song was gone before, and its copy stays for longestMissing. False when it
    /// did not work: try again.
    bool keep(const std::filesystem::path& song, const std::optional<Checksum>& replaced);
    /// After somebody has deleted a song in the app. It never comes back, not even from an older home folder. Give what
    /// was in it, if it could be read. If not, its copy says that. False when it did not work: try again.
    bool forget(const std::filesystem::path& song, const std::optional<Checksum>& content);

private:
    using Songs = std::vector<FileInFolder>;
    /// The copies of songs that are not in one home folder any more.
    struct Gone {
        UsedFolder used;
        Songs lost;    ///< So many of them at once that the app asks.
        Songs missing; ///< The app does not ask about these.
        bool isUnsure = false; ///< Nobody could look for some of the others.

        bool isEmpty() const { return lost.empty() && missing.empty(); }
    };
    struct Copy {
        enum class Kind { sound, song, missing, lost }; ///< The last ones are the last to go.
        Kind kind;
        std::filesystem::path file;
        std::uint64_t size = 0;
        std::string missingSince;
        std::optional<std::filesystem::file_time_type> changed;
        std::string nameAtHome; ///< Of a song that is to be copied from there.
    };
    enum class IsThere { yes, no, unknown };

    /// changedHere is the song that the app itself has just saved or deleted. It is not a lost one.
    std::unique_ptr<FolderLock> lock(const std::string& changedHere = {});
    HomeOfSongs copiesOf(const std::string& mark) const;
    // Nothing when nobody can tell just now.
    std::optional<std::vector<std::vector<UsedFolder>>> homesByMark();
    std::optional<std::size_t> turnOf(const std::string& mark);
    bool canBeAtHome(const Checksum& content);

    // One copy.
    DiskResult put(const std::filesystem::path& file, const std::string& contents,
                   std::optional<std::filesystem::file_time_type> changed);
    void finishPut(const std::filesystem::path& file);
    void finishAll();
    DiskResult copyNote(const HomeOfSongs& from, const HomeOfSongs& to);
    struct SavedNow {
        std::optional<Checksum> replaced; ///< What was in the file until then, if there was one.
    };
    bool copySong(const std::string& name, std::optional<std::filesystem::file_time_type> changed,
                  const FolderNote& note, const std::optional<SavedNow>& saved = {});
    bool giveUpOldState(const std::optional<Checksum>& old, const Checksum& now, const FolderNote& note);
    bool keepOldState(const std::string& name, const std::string& mark);
    bool removeCopyOf(const std::string& name, const std::string& mark, const std::optional<Checksum>& content);
    bool moveCopy(const std::filesystem::path& copy, const std::filesystem::path& to);

    // What is gone from the home folders gets a place of its own.
    bool lookAtHomes(const std::string& changedHere);
    bool lookAgain(const std::string& changedHere);
    bool clearPlaceFor(const std::string& name, const std::string& mark, const std::optional<Checksum>& replaced);
    bool isInOurPlace(const std::vector<UsedFolder>& places) const;
    std::optional<Gone> goneFrom(const std::vector<UsedFolder>& places, const std::string& changedHere);
    bool canBeGone(const UsedFolder& used);
    IsThere isThere(const UsedFolder& used, const FileInFolder& song);
    void divide(const Songs& songs, const Songs& away, const Songs& unknown, Gone& gone);
    void followNewNames(const UsedFolder& used, Songs& away);
    bool areAllAside();
    bool putAside(const Gone& gone);
    bool putThoseFromBefore(const Gone& gone);
    bool giveUpMissing(const Gone& gone);
    bool moveAside(const LostSongs& from, const FileInFolder& song, const std::string& missingSince);
    DiskResult describe(const HomeOfSongs& aside, const LostSongs& from, const std::string& missingSince);
    std::vector<LostSongs> allIn(std::string_view group);

    // Then they come back, or they go.
    bool takeOutThoseWithoutQuestion(const LostSongs& lost);
    bool isInItsPlace(const LostSongs& lost, const FileInFolder& song);
    bool hasSongs(const HomeOfSongs& copies);
    void endListWithoutCopies(BringOver& over);
    std::vector<NotBrought> notBack(const SongsToBringBack& songs, const BroughtOver& end);
    void handOver(const LostSongs& lost, const BroughtOver& end);
    bool removeFrom(std::string_view group, const Checksum& content);
    void removeOldMissing();
    void removeEmptyGroups();

    void addMissing(const GoOn& goOn);
    std::vector<Copy> allCopies();
    std::vector<Copy> thoseWithRoom(std::vector<Copy> copies) const;
    void removeThoseWithoutRoom();

    Disk& disk;
    const std::filesystem::path folder;
    const HomeOfSongs home;
    const UserFolders user;
    const std::uint64_t mostBytes;
    UsedFolders homes;
    GivenUp given;
    bool hasLooked = false;
    bool isUnsure = false; ///< Look again whether songs are gone from the home folder in use.
    std::vector<Gone> notAside; ///< These have no place of their own yet.
};

} // namespace iconsequence
