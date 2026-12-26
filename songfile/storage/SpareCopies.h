#pragma once

#include "songfile/storage/BringOver.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/UsedFolders.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace iconsequence {

/// The copies of songs whose home folder is gone. They stay as they are until somebody has them back or drops them.
struct LostSongs {
    HomeOfSongs home;               ///< Where the songs were.
    bool isHomeThere = false;       ///< Only its folder Songs or Sounds is gone.
    HomeOfSongs copies; ///< In the app's private folder, with the note of the lost one. So BringOver takes it for that.
};

struct SongsToBringBack {
    LostSongs lost;
    std::vector<FileInFolder> songs; ///< Those that are not here, with their names from the home folder.
    bool isAgreed = false;           ///< Somebody has said yes at an earlier start, and it was not finished.

    std::vector<std::string> names() const;
};

/// The newest state of the songs in the home folders of this user, once more in the app's private folder. If a home
/// folder is gone, the app can bring its songs back. This is "Spare copies" in docs/spec/saving-and-export.md.
///
/// The person's own sounds are kept in the same way. What is said about songs here also holds for them.
///
/// All of it can take a while. Use it on another thread than the screen's. Other running copies of the app may do the
/// same.
class SpareCopies {
public:
    static constexpr std::uint64_t usualLimit = 100'000'000;

    /// The folder is a private one that is there for nothing else. The home folder is the one of this copy of the app.
    SpareCopies(Disk& disk, std::filesystem::path folder, HomeOfSongs home, UserFolders user,
                std::uint64_t mostBytes = usualLimit);

    /// Set it before anything else. On such a drive nobody can tell a folder that was deleted from one that is on
    /// another stick. So the app takes it for lost only if a part of it is still there.
    std::function<bool(const std::filesystem::path&)> isOnRemovableDrive;

    /// The copies of a home folder that is gone get a place of their own, where no other song can take their names.
    /// Every other function does this too if it comes first, but call this one before somebody can save something.
    void start();
    /// Then ask about one folder after the other, until there is none. Somebody who wants to decide later is asked
    /// again at the next start, and until then not about any other folder: the newest one knows best which songs were
    /// deleted on purpose.
    std::optional<SongsToBringBack> nextToBringBack(const GoOn& goOn = {});
    /// Nothing is replaced. The copies go only when all songs are here.
    BroughtOver bringBack(const LostSongs& lost, const GoOn& goOn = {});
    /// Nobody wants them, and they are not offered again. False when some of them are still there: try again.
    bool drop(const LostSongs& lost);

    /// Then this makes the copies fit the songs that are in the home folders now.
    void tidy();

    /// After a song was saved. Files outside the home folder have no copy. False when it did not work: try again.
    bool keep(const std::filesystem::path& song);
    /// After somebody has deleted a song in the app. It never comes back, not even from an older home folder. Give what
    /// was in it, if it could be read. False when it did not work: try again.
    bool forget(const std::filesystem::path& song, const std::optional<Checksum>& content);

private:
    using Songs = std::vector<FileInFolder>;
    struct Listed {
        Songs files;
        bool isComplete = true; ///< False when a folder could not be read.
    };
    struct Copy {
        std::filesystem::path file;
        std::optional<std::filesystem::file_time_type> changed;
        std::uint64_t size = 0;
        bool isSong = true;     ///< Or else a sound.
        bool isLost = false;    ///< Its home folder is gone.
        std::string nameAtHome; ///< Of a song that is to be copied from there.
    };

    std::unique_ptr<FolderLock> lock();
    bool areLostOnesAside() const;
    HomeOfSongs copiesOf(const std::string& mark) const;
    Known knownFor(const LostSongs& lost);

    Listed filesIn(const HomeOfSongs& place, const std::string& start, bool alsoInside);
    Songs songsIn(const HomeOfSongs& copies);
    Songs songsAtHome();
    std::optional<std::filesystem::file_time_type> changedOf(const std::filesystem::path& file);

    DiskResult put(const std::filesystem::path& file, const std::string& contents,
                   std::optional<std::filesystem::file_time_type> changed);
    void finishPut(const std::filesystem::path& file);
    void finishAll();
    DiskResult copyNote(const HomeOfSongs& from, const HomeOfSongs& to);
    bool copySong(const std::string& name, std::optional<std::filesystem::file_time_type> changed,
                  const HomeOfSongs& copies);

    bool findLostOnes();
    std::optional<Songs> lostSongsOf(const UsedFolder& used);
    bool putAside(const UsedFolder& used, const Songs& songs);
    DiskResult describe(const HomeOfSongs& aside, const UsedFolder& used);
    std::vector<LostSongs> allLost();
    void removeThoseThatAreBack(const LostSongs& lost);
    bool remove(const LostSongs& lost);
    bool removeFromLost(const Checksum& content);

    void removeDeleted(const std::string& mark, const std::vector<UsedFolder>& used);
    void addMissing();
    std::vector<Copy> allCopies();
    std::vector<Copy> thoseWithRoom(std::vector<Copy> copies) const;
    void removeOldest();

    Disk& disk;
    const std::filesystem::path folder;
    const HomeOfSongs home;
    const UserFolders user;
    const std::uint64_t mostBytes;
    UsedFolders homes;
    bool hasLooked = false;
    std::vector<std::pair<UsedFolder, Songs>> notAside; ///< Lost ones that have no place of their own yet.
};

} // namespace iconsequence
