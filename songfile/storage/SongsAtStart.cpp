#include "songfile/storage/SongsAtStart.h"

#include "songfile/storage/Places.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

/// One way along the row of home folders, up to the first one that is not done.
class Search {
public:
    Search(Disk& usedDisk, SpareCopies& copies, UsedFolders& usedHomes, fs::path itsList, BringOver bringOver,
           HomeOfSongs itsHome, bool itMustAsk, bool& itHasWaited)
        : disk(usedDisk), spare(copies), homes(usedHomes), listOfHomes(std::move(itsList)),
          over(std::move(bringOver)), home(std::move(itsHome)), mustAsk(itMustAsk),
          hasWaited(itHasWaited)
    {
    }

    NextSongs run(const HomeOfSongs& inDocuments, const GoOn& goOn)
    {
        next.isAnotherAtWork = !spare.start();
        if (next.isAnotherAtWork)
            return next;
        next.unreadableList = spare.unreadableList();
        if (next.unreadableList)
            return next;
        static_cast<void>(homes.isHere(home));
        // The note of the folder where somebody said it can be gone, or that folder comes later in the row.
        mustAsk = mustAsk || homes.hasNo();
        const auto row = homes.newestFirst(home.folder);
        if (!row) {
            const DiskResult why = homes.look();
            next.unreadableList = {listOfHomes, why == DiskResult::done ? DiskResult::inUse : why, {}};
            return next;
        }
        static_cast<void>(isDoneWithBegun(*row, inDocuments, goOn) && isDoneWithLostParts(*row, goOn) &&
                          isDoneWithRow(*row, goOn) && isDoneWithDocuments(*row, inDocuments));
        return next;
    }

private:
    /// An earlier start has not finished with one of them. Nothing else can come before that.
    bool isDoneWithBegun(const std::vector<UsedFolder>& row, const HomeOfSongs& inDocuments, const GoOn& goOn)
    {
        FolderNote note;
        static_cast<void>(readFolderNote(disk, home.folder, note)); // If that fails, the first look says so.
        if (!note.unfinished)
            return true;
        next.lost = spare.nextToBringBack(goOn); // If that folder is gone since then.
        if (next.lost)
            return false;
        static_cast<void>(readFolderNote(disk, home.folder, note));
        if (!note.unfinished) // Its songs are here or deleted by now, and that was noted.
            return true;
        // The note itself knows which one it is, but not where it is now if somebody has moved it.
        const auto isIt = [&](const UsedFolder& each) { return each.isThere && each.mark == note.unfinished->mark; };
        const auto found = std::ranges::find_if(row, isIt);
        return isDoneWith(found == row.end() ? inDocuments : found->home, true);
    }

    /// Those of this home folder come before all others, and so do those that have no place in the row.
    bool isDoneWithLostParts(const std::vector<UsedFolder>& row, const GoOn& goOn)
    {
        const auto marks = spare.marksOfLost();
        if (!marks) {
            const NotBrought justNow{listOfHomes.parent_path(), DiskResult::inUse, {}};
            next.unreadableList = spare.unreadableList().value_or(justNow);
            return false;
        }
        lost = *marks;
        const std::string own = markOf(disk, home.folder);
        return std::ranges::all_of(lost, [&](const std::string& mark) {
            const bool isInRow = std::ranges::find(row, mark, &UsedFolder::mark) != row.end();
            return (mark != own && isInRow) || isDoneWithLost(mark, goOn);
        });
    }

    bool isDoneWithRow(const std::vector<UsedFolder>& row, const GoOn& goOn)
    {
        return std::ranges::all_of(row, [&](const UsedFolder& each) {
            const bool hasCopies = std::ranges::find(lost, each.mark) != lost.end();
            if (hasCopies && !isDoneWithLost(each.mark, goOn))
                return false;
            // Nobody has to wait for a stick on which nothing was saved. But a song can have been deleted there.
            const bool isItGone = isGone(each);
            const bool mustWait = !isItGone && (each.isThere || !each.wasOnlyStarted);
            if (mustWait)
                return isDoneWith({each.home.folder, each.home.isOnlyOurs, each.mark},
                                  each.isThere && !each.wasOnlyStarted);
            if (hasCopies)
                return true;
            // Its copies know what was deleted there. If the app still cannot put them aside a little later, it goes on
            // and says that it does not know that.
            if (isItGone && spare.mustLookAgainAt(each) && !hasWaited) {
                next.isAnotherAtWork = hasWaited = true;
                return false;
            }
            goneUnknown.push_back(each.home.folder);
            return true;
        });
    }

    bool isDoneWithDocuments(const std::vector<UsedFolder>& row, const HomeOfSongs& inDocuments)
    {
        const auto isIt = [&](const UsedFolder& each) { return isSame(each.home, inDocuments); };
        return std::ranges::any_of(row, isIt) || isDoneWith(inDocuments, true);
    }

    bool isDoneWithLost(const std::string& mark, const GoOn& goOn)
    {
        next.lost = spare.nextToBringBack(goOn, mark);
        return !next.lost && spare.isDoneWith(mark);
    }

    /// Not sure means that it can be another folder that is in that place now, or one that nobody has worked in.
    bool isDoneWith(const HomeOfSongs& from, bool isSure)
    {
        using Next = SongsElsewhere::Next;
        const auto look = [&] {
            SongsElsewhere found = over.lookAt(from, mustAsk || !isSure || !goneUnknown.empty());
            const auto isGoneUnread = [](const NotBrought& each) { return each.why == DiskResult::missing; };
            GoneUnread gone{.from = from, .files = {}};
            for (const NotBrought& each : found.notReadable)
                if (isGoneUnread(each))
                    gone.files.push_back(each.file);
            if (!gone.files.empty())
                next.goneUnread.push_back(std::move(gone));
            std::erase_if(found.notReadable, isGoneUnread);
            return found;
        };
        SongsElsewhere found = look();
        if (found.next == Next::remember) {
            over.remember(from);
            found = look();
        }
        if (found.isSettled)
            return true;
        next.isAnotherAtWork = found.next == Next::remember; // Or the note is in use by another program.
        if (found.isForNewCopy)
            std::ranges::copy(goneUnknown, std::back_inserter(found.givenUpUnread));
        next.elsewhere = std::move(found);
        return false;
    }

    /// With all that was noted there. On a stick it can also be that another one has the same letter now.
    /// But if it has the mark now, its note could only not be read a moment ago.
    bool isGone(const UsedFolder& used) const
    {
        const std::string mark = markOf(disk, used.home.folder);
        return !used.isThere && mark != used.mark &&
               (isDeleted(disk, used.home.folder) || !mark.empty() || isSame(used.home, home));
    }

    bool isSame(const HomeOfSongs& one, const HomeOfSongs& other) const
    {
        return one.folder == other.folder || disk.isSameFile(one.folder, other.folder).value_or(false);
    }

    Disk& disk;
    SpareCopies& spare;
    UsedFolders& homes;
    const fs::path listOfHomes;
    BringOver over;
    const HomeOfSongs home;
    bool mustAsk;
    bool& hasWaited;
    std::vector<std::string> lost;     ///< The marks of those that are gone and have spare copies.
    /// Gone without any, or away. A song that was deleted there can come from an older one.
    std::vector<fs::path> goneUnknown;
    NextSongs next;
};

} // namespace

SongsAtStart::SongsAtStart(Disk& usedDisk, SpareCopies& copies, HomeOfSongs itsHome, HomeOfSongs documents,
                           UserFolders itsUser, fs::path usedFolders)
    : disk(usedDisk), spare(copies), home(std::move(itsHome)), inDocuments(std::move(documents)),
      user(std::move(itsUser)), listOfHomes(std::move(usedFolders)), homes(usedDisk, listOfHomes)
{
}

NextSongs SongsAtStart::next(const GoOn& goOn)
{
    const bool isOnStick = isOnRemovableDrive && isOnRemovableDrive(home.folder);
    return Search(disk, spare, homes, listOfHomes, BringOver(disk, home, user, goOn), home, mustAsk || isOnStick,
                  hasWaited)
        .run(inDocuments, goOn);
}

BroughtOver SongsAtStart::bring(const SongsElsewhere& found, const GoOn& goOn)
{
    static_cast<void>(homes.isInUse(home)); // If that fails, bringing over tells why it cannot write.
    return BringOver(disk, home, user, goOn).bring(found);
}

LeftThere SongsAtStart::leaveThere(const SongsElsewhere& found)
{
    if (!homes.saidNo(home)) // The next copy of the app would not hear of the answer. So the app asks again.
        return {.files = {}, .notNoted = DiskResult::failed};
    return BringOver(disk, home, user).leaveThere(found);
}

bool SongsAtStart::forget(const fs::path& song, const std::optional<Checksum>& content,
                          const std::optional<HomeThen>& then)
{
    return spare.forget(song, content, then) && (!nameInHome(disk, home.folder, song) || homes.isInUse(home));
}

BroughtBack SongsAtStart::bringBack(const SongsToBringBack& songs, const GoOn& goOn)
{
    static_cast<void>(homes.isInUse(home));
    return spare.bringBack(songs, goOn);
}

DiskResult SongsAtStart::drop(const SongsToBringBack& songs)
{
    return homes.saidNo(home) ? spare.drop(songs) : DiskResult::failed;
}

} // namespace iconsequence
