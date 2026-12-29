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
#include <map>
#include <memory>
#include <optional>
#include <set>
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
    std::string drive = {};   ///< The number of its drive, as in UsedFolder. Only while the app asks about them.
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
/// No copy goes, and none is written over, without one of two reasons. Either the same was read in another file a
/// moment before, here or in the home folder. Or somebody has said so for this home folder and for what is in the copy:
/// they have saved the song again there, or have answered that nobody wants the copies. When that is not certain, such
/// as on a drive without a number, the copy is put aside among the missing ones. So is the one of a song that somebody
/// has deleted in the app.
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

    /// Whether there is a copy of exactly this content that certainly belongs to this home folder, and not to one from
    /// which somebody has copied it. Any thread may ask that.
    static bool hasCopyOf(Disk& disk, const std::filesystem::path& folder, const std::filesystem::path& home,
                          const std::filesystem::path& song, const Checksum& content);

    // Set these before anything else.
    /// On such a drive nobody can tell a folder that was deleted from one that is on another stick. So the app takes it
    /// for lost only if a part of it is still there, or if the app itself runs from the same drive.
    std::function<bool(const std::filesystem::path&)> isOnRemovableDrive;
    /// Whether the app could open a file with this name and content. If not, it does not replace a copy.
    std::function<bool(const std::string& name, const std::string& contents)> isWhole;
    /// The date where the person is.
    std::function<std::chrono::sys_days()> today;
    /// For the folder of another copy of the app, in which somebody saves from this one. That does not count as going
    /// back to it: it keeps its turn, and no old state is given up. The same song can be in the folder in use.
    bool isOfAnotherCopy = false;
    /// Off in this release. If it is on, copies also go when their song has been missing for longestMissing, and when
    /// there is no room, the oldest go first. The release that turns it on must count the days from its own first run.
    bool removesByItself = false;

    /// Looks which songs are gone from their home folders, and puts their copies aside, where no other song can take
    /// their names. If at least half of the songs, sounds or presets of a folder are gone at once, the app asks about
    /// them. If fewer are gone, somebody has probably deleted them, and the copies are only put aside.
    ///
    /// Every other function does this too if it comes first, but call this one before somebody can save something.
    /// False while another running copy of the app is at work here: try again.
    bool start();
    /// Whether the last call that needed the copies could do nothing for that reason.
    bool wasAnotherAtWork() const { return isAnotherAtWork; }
    /// What the app has noted about the copies, if it cannot read that just now. Then nobody can tell which songs are
    /// lost and which were deleted on purpose. So no copy changes, and nobody is asked about any song.
    std::optional<NotBrought> unreadableList();
    /// Home folders that are gone and whose copies nobody has dropped or brought back, by their marks. The one with the
    /// newest song comes first. Nothing when nobody can tell just now.
    std::optional<std::vector<std::string>> marksOfLost();
    /// After nextToBringBack(). Nothing is left to ask about, except songs that nobody can read just now. These must
    /// not hold up the questions about other folders.
    bool isDoneWith(const std::string& mark);
    /// Copies of songs from this folder, which is gone, are not put aside yet: something could not be read or written
    /// just now. The next start() looks again.
    bool mustLookAgainAt(const UsedFolder& gone);
    /// Then ask about one folder after the other, until there is none. Somebody who wants to decide later is asked
    /// again at the next start, and until then not about any other folder: the newest one knows best which songs were
    /// deleted on purpose. With a mark, it is only about that home folder.
    std::optional<SongsToBringBack> nextToBringBack(const GoOn& goOn = {}, const std::string& onlyWithMark = {});
    /// Nothing is replaced. The copies go only when all songs are here. Each one that is not here is in missing, unless
    /// somebody has closed the app.
    BroughtBack bringBack(const SongsToBringBack& songs, const GoOn& goOn = {});
    /// Nobody wants them, and they are not offered again. If this is not done, the app asks again about those that are
    /// still there.
    DiskResult drop(const SongsToBringBack& songs);

    /// Then this makes the copies fit the songs that are in the home folder now. If it is stopped between two songs,
    /// the next start goes on.
    void tidy(const GoOn& goOn = {});

    /// Tells that a song in the home folder is about to get another name. Its old name is not a lost song while the
    /// app follows that rename.
    void willRename(const std::filesystem::path& from);
    /// After a song was saved. Files outside the home folder have no copy. Give what was in the file that it replaced,
    /// and what the app has saved. If the copy is of another state, that song was gone before, and its copy is put
    /// aside. So it is if nobody can tell whether it is the one of another stick with the same letter, but only the
    /// first time: what this object itself has copied from this song is not of another one. False when it did not work,
    /// when the file is damaged by now, or when it was saved in another home folder than the one that is there now: try
    /// again.
    bool keep(const std::filesystem::path& song, const std::optional<Checksum>& replaced,
              const std::optional<Checksum>& content = {}, const HomeThen& then = {});
    /// The same after a song in the home folder got another name in there. If it was saved right before that, one call
    /// tells of both. Its copy follows, so that nobody takes the state from before the save for a lost song.
    bool renamed(const std::filesystem::path& from, const std::filesystem::path& to,
                 const std::optional<Checksum>& replaced, const std::optional<Checksum>& content,
                 const HomeThen& then = {});
    /// After somebody has deleted a song in the app. Its copy is put aside. It is not offered again, not even from an
    /// older home folder. Give what was in it, if it could be read. If not, an older home folder can offer it. False
    /// when it did not work, or when another home folder is there than the one in which it was deleted: try again.
    bool forget(const std::filesystem::path& song, const std::optional<Checksum>& content,
                const std::optional<HomeThen>& then = {});

    /// After tidy() or keep(). True when the copies of the songs in the home folders have filled their room, so that
    /// the app makes no new ones, and nobody has read that yet.
    bool mustTellOfNoRoom();
    /// Somebody has read it. Now it is not said again until there was room for such a copy.
    void toldOfNoRoom();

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
        /// The last ones are the last to go. A preset counts as a sound.
        enum class Kind { sound, song, missing, lost };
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
    std::optional<bool> canBeAtHome(const Checksum& content); ///< Nothing while nobody can tell.

    // One copy.
    DiskResult put(const std::filesystem::path& file, const std::string& contents,
                   std::optional<std::filesystem::file_time_type> changed);
    bool finishPut(const std::filesystem::path& file);
    void finishAll();
    DiskResult copyNote(const HomeOfSongs& from, const HomeOfSongs& to);
    struct SavedNow {
        std::optional<Checksum> replaced; ///< What was in the file until then, if there was one.
        std::optional<Checksum> content;  ///< What the app has saved. Nothing when nobody knows.
    };
    /// no means that the last copy stays on purpose, and notNow that it is to be tried again.
    enum class Copied { yes, no, notNow };
    Copied copySong(const std::string& name, std::optional<std::filesystem::file_time_type> changed,
                    const FolderNote& note, const std::optional<SavedNow>& saved = {});
    bool giveUpOldState(const std::optional<Checksum>& old, const Checksum& now, const FolderNote& note);
    bool isCopyOfThisSong(const std::string& name, const std::string& mark, const Checksum& last);
    bool isAmongMissing(const Checksum& content);
    bool keepOldState(const std::string& name, const std::string& mark);
    bool copyOldState(const std::string& name, const std::string& mark);
    bool giveUpDeleted(const Checksum& content, const FolderNote& note);
    bool copyFollows(const std::string& before, const std::string& now);
    bool moveCopy(const std::filesystem::path& copy, const std::filesystem::path& to);

    // What is gone from the home folders gets a place of its own.
    bool lookAtHomes(const std::string& changedHere);
    bool lookAgain(const std::string& changedHere);
    bool clearPlaceFor(const std::string& name, const std::string& mark);
    bool isOurPlace(const UsedFolder& used) const;
    bool isInOurPlace(const std::vector<UsedFolder>& places) const;
    bool isOnOwnDrive();
    bool canBeOnOtherDrive(const UsedFolder& used);
    std::optional<Gone> goneFrom(const std::vector<UsedFolder>& places, const std::string& changedHere);
    bool canBeGone(const UsedFolder& used);
    IsThere isThere(const UsedFolder& used, const FileInFolder& song);
    bool divide(const Songs& songs, const Songs& away, const Songs& unknown, Gone& gone);
    void followNewNames(const UsedFolder& used, Songs& away, std::set<std::string>& perhapsThere);
    bool areAllAside();
    bool putAside(const Gone& gone);
    bool putThoseFromBefore(const Gone& gone);
    bool giveUpMissing(const Gone& gone);
    bool moveAside(const LostSongs& from, const FileInFolder& song, const std::string& missingSince);
    DiskResult putIntoGroup(const LostSongs& from, const std::string& name, const std::string& missingSince,
                            const std::function<DiskResult(const std::filesystem::path& to)>& put);
    DiskResult describe(const HomeOfSongs& aside, const LostSongs& from, const std::string& missingSince);
    struct PutAside {
        std::vector<LostSongs> all;
        bool isComplete; ///< False when something in there could not be read.
    };
    PutAside lookIn(std::string_view group);
    std::vector<LostSongs> allIn(std::string_view group);

    // Then they come back, or they go.
    bool takeOutThoseWithoutQuestion(const LostSongs& lost);
    bool isGivenUp(const Checksum& content, const LostSongs& lost) const;
    bool hasOneGivenUp(const SongsElsewhere& found, const LostSongs& lost) const;
    bool areOnlySongs(const HomeOfSongs& copies, const std::vector<NotBrought>& all);
    bool isInItsPlace(const LostSongs& lost, const FileInFolder& song);
    bool hasSongs(const HomeOfSongs& copies);
    void endListWithoutCopies(BringOver& over);
    std::vector<NotBrought> notBack(const SongsToBringBack& songs, const BroughtOver& end);
    void handOver(const LostSongs& lost, const BroughtOver& end);
    void removeOldMissing();
    void removeEmptyGroups();

    void addMissing(const GoOn& goOn);
    Copy copyAt(const HomeOfSongs& place, const FileInFolder& song, Copy::Kind kind);
    std::vector<Copy> keptCopies();
    std::vector<Copy> allCopies();
    static bool isWorthMore(const Copy& one, const Copy& other);
    std::vector<Copy> thoseWithRoom(std::vector<Copy> copies) const;
    std::vector<Copy> newOnesWithRoom(std::vector<Copy> news);
    std::vector<Copy> newOnesBesideTheOthers(std::vector<Copy> news,
                                             const std::map<std::filesystem::path, Copy>& there);
    bool hasRoomFor(const std::filesystem::path& copy, std::uint64_t size);
    bool fits(std::uint64_t size, std::uint64_t last, std::uint64_t& bytes);
    void removeOldMessage(std::uint64_t bytes);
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
    std::optional<std::uint64_t> missingRoom; ///< What the smallest new copy needs for which there was no room.
    bool isAnotherAtWork = false;
    /// Places of lost songs where all that are left cannot be read, or are here already.
    std::set<std::filesystem::path> withoutQuestion;
    std::vector<Gone> notAside; ///< These have no place of their own yet.
    /// What this object has copied last from each song, by its home folder and its name there.
    std::map<std::pair<HomeThen, std::string>, Checksum> copiedHere;
    /// Old names of renames that the app has not followed yet. They are not lost songs.
    std::set<std::string> renaming;
};

} // namespace iconsequence
