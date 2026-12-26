#include "songfile/storage/SpareCopies.h"
#include "songfile/storage/SpareDiagnostic.h"

#include "songfile/format/FileLimits.h"
#include "songfile/storage/HomeFiles.h"
#include "songfile/storage/NoteLines.h"
#include "songfile/storage/Places.h"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

// Names in the private folder. No name may change once a release has written it.
constexpr std::string_view keptGroup = "kept";
constexpr std::string_view lostGroup = "lost";
constexpr std::string_view missingGroup = "missing"; ///< People look into this one.
constexpr std::string_view whereName = "where";
constexpr std::string_view homesName = "homes";
constexpr std::string_view givenUpName = "given-up";
constexpr std::string_view toldName = "no-room-was-told";
constexpr std::string_view begunEnding = ".begun";
constexpr std::string_view nextEnding = ".next";
constexpr std::string_view lastEnding = ".last";

constexpr std::size_t longestNote = 64 * 1024 * 1024;

/// So many times a home folder can be gone while nobody answers. More only means that no folder can be made here.
constexpr int mostTimesLost = 1'000;

fs::path with(const fs::path& file, std::string_view ending)
{
    fs::path longer = file;
    longer += ending;
    return longer;
}

/// The mark comes from a file that anybody can change, and must not lead to another folder.
bool canBeFolder(const std::string& mark)
{
    const auto isPlain = [](char each) {
        return (each >= 'a' && each <= 'z') || (each >= 'A' && each <= 'Z') || (each >= '0' && each <= '9');
    };
    return !mark.empty() && mark.size() <= 64 && std::ranges::all_of(mark, isPlain);
}

template <typename Number>
Number numberIn(std::string_view text)
{
    Number number = 0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

std::string textOf(std::chrono::sys_days day)
{
    const std::chrono::year_month_day date(day);
    const auto withTwoDigits = [](unsigned number) { return (number < 10 ? "0" : "") + std::to_string(number); };
    return std::to_string(static_cast<int>(date.year())) + "-" + withTwoDigits(static_cast<unsigned>(date.month())) +
           "-" + withTwoDigits(static_cast<unsigned>(date.day()));
}

std::optional<std::chrono::sys_days> dayIn(std::string_view text)
{
    if (text.size() != 10)
        return std::nullopt;
    const std::chrono::year_month_day date{std::chrono::year(numberIn<int>(text.substr(0, 4))),
                                           std::chrono::month(numberIn<unsigned>(text.substr(5, 2))),
                                           std::chrono::day(numberIn<unsigned>(text.substr(8, 2)))};
    return date.ok() ? std::optional(std::chrono::sys_days(date)) : std::nullopt;
}

/// Whether another drive can be in the place of this one. Then the folder can still be there, with all its songs.
bool canBeOut(Disk& disk, const std::string& drive, const fs::path& folder)
{
    return !drive.empty() && numberOfDriveAround(disk, folder) != drive;
}

std::optional<fs::file_time_type> dateOf(Disk& disk, const fs::path& file)
{
    std::vector<FileInFolder> files;
    static_cast<void>(disk.list(file.parent_path(), files));
    const auto found = std::ranges::find(files, iconsequence::textOf(file.filename()), &FileInFolder::name);
    return found == files.end() ? std::nullopt : found->changed;
}

void removeEmptyFolders(Disk& disk, const fs::path& folder)
{
    std::vector<std::string> inside;
    static_cast<void>(disk.listFolders(folder, inside));
    for (const std::string& each : inside)
        if (!disk.isLink(folder / pathOf(each)))
            removeEmptyFolders(disk, folder / pathOf(each));
    static_cast<void>(disk.removeEmptyFolder(folder));
}

} // namespace

std::vector<std::string> SongsToBringBack::names() const
{
    std::vector<std::string> all;
    for (const FileInFolder& song : songs)
        all.push_back(song.name);
    return all;
}

SpareCopies::SpareCopies(Disk& usedDisk, fs::path itsFolder, HomeOfSongs itsHome, UserFolders itsUser,
                         std::uint64_t limit)
    : isWhole([](const std::string&, const std::string& contents) { return !contents.empty(); }),
      today([] { return std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now()); }),
      disk(usedDisk), folder(std::move(itsFolder)), home(std::move(itsHome)), user(std::move(itsUser)),
      mostBytes(limit), homes(usedDisk, folder / homesName), given(usedDisk, folder / givenUpName)
{
}

bool SpareCopies::hasCopyOf(Disk& disk, const fs::path& folder, const fs::path& home, const fs::path& song,
                            const Checksum& content)
{
    const std::string mark = markOf(disk, home);
    const auto name = nameInHome(disk, home, song);
    Checksum there;
    return name && canBeFolder(mark) && UsedFolders{disk, folder / homesName}.isOnlyHere(home) &&
           disk.checksum(HomeOfSongs{folder / keptGroup / mark, true}.at(*name), there) == DiskResult::done &&
           there == content;
}

bool SpareCopies::start()
{
    return lock() != nullptr || !isAnotherAtWork;
}

std::optional<NotBrought> SpareCopies::unreadableList()
{
    const fs::path lost = folder / lostGroup;
    std::vector<std::string> groups;
    if (const DiskResult listed = disk.listFolders(lost, groups); listed != DiskResult::done && !isDeleted(disk, lost))
        return NotBrought{lost, listed, {}};
    std::vector<fs::path> lists{folder / givenUpName, folder / homesName};
    for (const std::string& group : groups) {
        const HomeOfSongs copies{lost / pathOf(group), true};
        if (!songsBelow(disk, copies).isComplete) // Without them, the app would go on as if nothing were lost.
            return NotBrought{lost, DiskResult::failed, {}};
        lists.push_back(copies.folder / whereName);
    }
    for (const fs::path& list : lists)
        if (const DiskResult read = lookAtNote(disk, list); read != DiskResult::done)
            return NotBrought{list, read, {}};
    return std::nullopt;
}

/// Only one copy of the app changes something here at a time. Nothing when another one does, and when the app cannot
/// read what was deleted.
std::unique_ptr<FolderLock> SpareCopies::lock(const std::string& changedHere)
{
    std::unique_ptr<FolderLock> taken;
    static_cast<void>(disk.makeFolder(folder)); // If that fails, there is no lock either.
    const auto locked = disk.lock(folder / "lock", taken);
    spareDiagnostic::record(disk, spareDiagnostic::worker, "Spare/<lock> result", static_cast<int>(locked));
    isAnotherAtWork = locked == DiskResult::inUse;
    if (!taken)
        return nullptr;
    if (!given.read()) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "spare list read failed");
        return nullptr;
    }
    if (!hasLooked) {
        finishAll();
        hasLooked = lookAtHomes(changedHere);
        static_cast<void>(areAllAside());
    } else {
        static_cast<void>(isUnsure ? lookAgain(changedHere) : areAllAside());
    }
    return taken;
}

/// Before that, a change could replace the last copy of a song.
bool SpareCopies::areAllAside()
{
    std::erase_if(notAside, [this](const Gone& gone) { return putAside(gone); });
    return hasLooked && notAside.empty();
}

HomeOfSongs SpareCopies::copiesOf(const std::string& mark) const
{
    return {folder / keptGroup / mark, true};
}

/// There can be more than one with the same mark while nobody has started the app in a copy of a home folder.
std::optional<std::vector<std::vector<UsedFolder>>> SpareCopies::homesByMark()
{
    const auto row = homes.newestFirst();
    if (!row)
        return std::nullopt;
    std::map<std::string, std::vector<UsedFolder>> all;
    for (const UsedFolder& used : *row)
        if (canBeFolder(used.mark))
            all[used.mark].push_back(used);
    std::vector<std::vector<UsedFolder>> homesOfEach;
    for (auto& [mark, places] : all)
        homesOfEach.push_back(std::move(places));
    return homesOfEach;
}

std::optional<std::size_t> SpareCopies::turnOf(const std::string& mark)
{
    const auto all = homes.newestFirst();
    if (!all)
        return std::nullopt;
    const auto found = std::ranges::find(*all, mark, &UsedFolder::mark);
    return found == all->end() ? 0 : found->turn;
}

/// Under any name. Then the app does not note it as deleted.
std::optional<bool> SpareCopies::canBeAtHome(const Checksum& content)
{
    const FilesInHome songs = allSongsAt(disk, home);
    const auto found = SongsByContent(disk, home, songs.files).canHave(content);
    return found == false && !songs.isComplete ? std::nullopt : found;
}

// One copy

/// Replaces a file. As soon as the new state is complete, it counts: if the app is stopped then, finishPut() goes on.
DiskResult SpareCopies::put(const fs::path& file, const std::string& contents,
                            std::optional<fs::file_time_type> changed)
{
    if (!finishPut(file)) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "put stopped at staged file");
        return DiskResult::inUse;
    }
    Checksum there;
    if (disk.checksum(file, there) == DiskResult::done && there == checksumOf(contents)) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "put skipped equal bytes");
        if (changed)
            static_cast<void>(disk.setChanged(file, *changed));
        return DiskResult::done;
    }

    const fs::path begun = with(file, begunEnding);
    DiskResult result = disk.makeFolder(file.parent_path());
    if (result != DiskResult::done) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "spare parent mkdir failed", static_cast<int>(result));
        return result;
    }
    result = writeNewFile(disk, begun, contents);
    spareDiagnostic::record(disk, spareDiagnostic::worker, "put new file result", static_cast<int>(result));
    if (result != DiskResult::done)
        return result;
    if (changed) // With another date, the next start copies it again.
        static_cast<void>(disk.setChanged(begun, *changed));
    result = disk.rename(begun, with(file, nextEnding));
    if (result != DiskResult::done)
        return result;
    return finishPut(file) ? DiskResult::done : DiskResult::inUse;
}

/// The next state is complete as soon as it has its name, and the last one may go. So the next one gets the place, and
/// the last one only if the next one is gone. False while that does not work. Then both stay, and nothing else may take
/// the place. The last one can be the only one that is left. So it goes only when another state was really seen in the
/// place, or has just been put there. That nobody can look there proves nothing.
bool SpareCopies::finishPut(const fs::path& file)
{
    const fs::path next = with(file, nextEnding);
    const fs::path last = with(file, lastEnding);
    static_cast<void>(disk.remove(with(file, begunEnding)));
    if (!isFileDeleted(disk, next)) {
        if (disk.look(next) != Found::file)
            return false;
        if (disk.look(file) == Found::file && !isGone(disk.remove(last)))
            return false;
        // If the last one is still there, it is in the way of this.
        if (!isFileDeleted(disk, file) && !isGone(disk.rename(file, last)))
            return false;
        if (disk.rename(next, file) == DiskResult::done) {
            static_cast<void>(disk.remove(last));
            return true;
        }
        if (!isFileDeleted(disk, next))
            return false;
    }
    if (isFileDeleted(disk, last))
        return true;
    if (disk.look(file) != Found::file)
        return isFileDeleted(disk, file) && disk.rename(last, file) == DiskResult::done;
    static_cast<void>(disk.remove(last));
    return true;
}

void SpareCopies::finishAll()
{
    const HomeOfSongs all{folder, true};
    std::set<fs::path> begun;
    for (const FileInFolder& file : filesIn(disk, all, "", true).files)
        for (const std::string_view ending : {begunEnding, nextEnding, lastEnding})
            if (file.name.ends_with(ending))
                begun.insert(all.at(std::string_view(file.name).substr(0, file.name.size() - ending.size())));
    for (const fs::path& file : begun) // If one does not work, the next call for this file tries again.
        static_cast<void>(finishPut(file));
}

DiskResult SpareCopies::copyNote(const HomeOfSongs& from, const HomeOfSongs& to)
{
    std::string note;
    const DiskResult read = disk.read(noteIn(from.folder), longestNote, note);
    spareDiagnostic::record(disk, spareDiagnostic::worker, "home/<note> copy read", static_cast<int>(read));
    return read == DiskResult::done ? put(noteIn(to.folder), note, {}) : read;
}

SpareCopies::Copied SpareCopies::copySong(const std::string& name, std::optional<fs::file_time_type> changed,
                                          const FolderNote& note, const std::optional<SavedNow>& saved)
{
    const fs::path copy = copiesOf(note.mark).at(name);
    std::string contents;
    const DiskResult read = disk.read(home.at(name), largestFile, contents);
    spareDiagnostic::record(disk, spareDiagnostic::worker, "Songs/Bus.rib read", static_cast<int>(read));
    if (read == DiskResult::missing || read == DiskResult::tooBig || contents.size() > mostBytes) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "source missing or too large");
        return Copied::no;
    }
    if (!finishPut(copy)) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "Spare/<mark>/Songs/Bus.rib staged file could not settle");
        return Copied::notNow;
    }
    Checksum there;
    const auto checksum = disk.checksum(copy, there);
    spareDiagnostic::record(disk, spareDiagnostic::worker, "Spare/<mark>/Songs/Bus.rib checksum", static_cast<int>(checksum));
    const bool hasLast = checksum == DiskResult::done;
    if (read != DiskResult::done || (!hasLast && !isFileDeleted(disk, copy))) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "source or old spare unreadable");
        return Copied::notNow;
    } // Nobody may write over a copy that nobody can read.

    const Checksum now = checksumOf(contents);
    const bool isChanged = hasLast && there != now;
    const bool isWhatWasSaved = saved && saved->content == now;
    // Without a copy, even a damaged song is better than nothing. But after a save, the app tries again.
    const bool mustBeWhole = isChanged || (!hasLast && saved && saved->content);
    if (mustBeWhole && !isWhatWasSaved && !isWhole(name, contents)) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "source differs from saved content and is incomplete");
        return saved ? Copied::notNow : Copied::no;
    }
    if (saved && !removesByItself && !hasRoomFor(copy, contents.size())) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "spare room check skipped copy");
        return Copied::no;
    }
    // If something else is in the file than what was saved, nobody has said that the last copy may go for that.
    const bool isReplacedOnPurpose = saved && saved->replaced == there && (isWhatWasSaved || !saved->content);
    const auto mayGo = [&] {
        return (isReplacedOnPurpose && isCopyOfThisSong(name, note.mark, there)) || isAmongMissing(there);
    };
    if (!given.isBack(now)) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "could not update given-up list");
        return Copied::notNow;
    }
    if (isChanged && !mayGo() && !copyOldState(name, note.mark)) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "could not retain previous spare");
        return Copied::notNow;
    }
    if (put(copy, contents, changed) != DiskResult::done)
        return Copied::notNow;
    if (isChanged || !hasLast)
        copiedHere[{{note.mark, disk.numberOfDrive(home.folder)}, name}] = now;
    return !saved || giveUpOldState(saved->replaced, now, note) ? Copied::yes : Copied::notNow;
}

/// Somebody has changed a song in the app that came from another home folder. Its old state there is not a lost song.
bool SpareCopies::giveUpOldState(const std::optional<Checksum>& old, const Checksum& now, const FolderNote& note)
{
    if (isOfAnotherCopy || !old || old == now || !note.known.contains(*old))
        return true;
    const auto isStillHere = canBeAtHome(*old);
    if (isStillHere != false)
        return isStillHere.has_value();
    const auto turn = turnOf(note.mark);
    return turn && given.add({*old}, GivenUp::Why::deleted, *turn);
}

/// And not of the one on another stick that had the same letter and the same mark.
bool SpareCopies::isCopyOfThisSong(const std::string& name, const std::string& mark, const Checksum& last)
{
    const auto ours = copiedHere.find({{mark, disk.numberOfDrive(home.folder)}, name});
    const bool isOurs = ours != copiedHere.end() && ours->second == last;
    return isOurs || isOnOwnDrive() || homes.isAlwaysOnThisDrive(home, mark);
}

bool SpareCopies::isAmongMissing(const Checksum& content)
{
    return std::ranges::any_of(allIn(missingGroup), [&](const LostSongs& missing) {
        return std::ranges::any_of(songsBelow(disk, missing.copies).files, [&](const FileInFolder& song) {
            const fs::path copy = missing.copies.at(song.name);
            Checksum there;
            return disk.sizeOf(copy) == content.size && disk.checksum(copy, there) == DiskResult::done &&
                   there == content;
        });
    });
}

/// Nobody can tell whether the song that has the name now is the same one, or there is none any more. So this copy is
/// put aside.
bool SpareCopies::keepOldState(const std::string& name, const std::string& mark)
{
    const LostSongs from{
        .home = home, .mark = mark, .isHomeThere = true, .missingSince = {}, .copies = copiesOf(mark)};
    return moveAside(from, {name, {}}, textOf(today()));
}

/// The same before a new copy takes its place. Until then, this one stays there, too. Otherwise the app would not ask
/// about the song if its folder is gone before that has worked.
bool SpareCopies::copyOldState(const std::string& name, const std::string& mark)
{
    const LostSongs from{
        .home = home, .mark = mark, .isHomeThere = true, .missingSince = {}, .copies = copiesOf(mark)};
    const fs::path copy = from.copies.at(name);
    std::string contents;
    if (disk.read(copy, largestFile, contents) != DiskResult::done)
        return false;
    const auto write = [&](const fs::path& to) {
        const fs::path begun = with(to, begunEnding);
        static_cast<void>(disk.remove(begun));
        const DiskResult written = writeNewFile(disk, begun, contents);
        if (written != DiskResult::done)
            return written;
        if (const auto changed = dateOf(disk, copy))
            static_cast<void>(disk.setChanged(begun, *changed));
        const DiskResult named = disk.rename(begun, to);
        if (named != DiskResult::done)
            static_cast<void>(disk.remove(begun));
        return named;
    };
    return putIntoGroup(from, name, textOf(today()), write) == DiskResult::done;
}

/// If the same copy is there already, one of them goes.
bool SpareCopies::moveCopy(const fs::path& copy, const fs::path& to)
{
    static_cast<void>(disk.makeFolder(to.parent_path())); // If that fails, renaming fails too.
    if (!finishPut(to))
        return false;
    const DiskResult result = disk.rename(copy, to);
    if (result == DiskResult::taken && copy != to && areEqual(disk, copy, to))
        return isGone(disk.remove(copy));
    return result == DiskResult::done;
}

// Songs that are gone from their home folders

/// False when nobody can tell yet which songs of the home folder in use are gone.
bool SpareCopies::lookAtHomes(const std::string& changedHere)
{
    notAside.clear();
    isUnsure = false;
    if (unreadableList())
        return false;
    // Somebody may have moved it. Then its songs are not gone. Or it is a copy, and has the mark of another one still.
    if (!homes.isHere(home, isOfAnotherCopy))
        return false;
    FolderNote note;
    const auto usedHomes = homesByMark();
    if (!usedHomes || readFolderNote(disk, home.folder, note) != DiskResult::done)
        return false;
    for (const std::vector<UsedFolder>& places : *usedHomes) {
        const bool isOurs = places.front().mark == note.mark;
        const auto gone = goneFrom(places, isInOurPlace(places) ? changedHere : std::string());
        if (!gone && isOurs)
            return false;
        isUnsure = isUnsure || (gone && gone->isUnsure && isInOurPlace(places));
        if (gone && !gone->isEmpty())
            notAside.push_back(*gone);
    }
    return true;
}

/// The same for the home folder in use. Somebody can have deleted it while the app runs, and saving has made it again.
bool SpareCopies::lookAgain(const std::string& changedHere)
{
    const auto usedHomes = homesByMark();
    if (!usedHomes || unreadableList())
        return false;
    isUnsure = false;
    for (const std::vector<UsedFolder>& places : *usedHomes) {
        if (!isInOurPlace(places))
            continue;
        const auto gone = goneFrom(places, changedHere);
        isUnsure = isUnsure || !gone || gone->isUnsure;
        if (!gone)
            continue;
        std::erase_if(notAside, [&](const Gone& before) { return before.used.mark == gone->used.mark; });
        if (!gone->isEmpty())
            notAside.push_back(*gone);
    }
    return areAllAside();
}

/// Before the home folder had this mark, it can have had another one. Then the copy of the last state is there. But if
/// that was on another drive with the same letter, the song is still on it. Or somebody has moved the folder with the
/// other mark, and the app has not run there yet. So nobody has said anything about that copy, and it is put aside.
bool SpareCopies::clearPlaceFor(const std::string& name, const std::string& mark)
{
    const auto usedHomes = homesByMark();
    if (!usedHomes)
        return false;
    for (const std::vector<UsedFolder>& places : *usedHomes) {
        const std::string& other = places.front().mark;
        const fs::path copy = copiesOf(other).at(name);
        const auto ours = std::ranges::find_if(places, [this](const UsedFolder& each) { return isOurPlace(each); });
        if (other == mark || ours == places.end() || canBeOnOtherDrive(*ours) || isFileDeleted(disk, copy))
            continue;
        const bool isTheSame = areEqual(disk, copy, copiesOf(mark).at(name));
        if (isTheSame ? !isGone(disk.remove(copy)) : !keepOldState(name, other))
            return false;
    }
    return true;
}

bool SpareCopies::isOurPlace(const UsedFolder& used) const
{
    return used.home.folder == home.folder;
}

bool SpareCopies::isInOurPlace(const std::vector<UsedFolder>& places) const
{
    return std::ranges::any_of(places, [this](const UsedFolder& each) { return isOurPlace(each); });
}

/// On the one with the app's private folder. No other drive can have been in its place.
bool SpareCopies::isOnOwnDrive()
{
    const std::string drive = disk.numberOfDrive(home.folder);
    return !drive.empty() && drive == disk.numberOfDrive(folder);
}

/// Two sticks can have the same letter, one after the other.
bool SpareCopies::canBeOnOtherDrive(const UsedFolder& used)
{
    return used.drive.empty() ? !isOnOwnDrive() : canBeOut(disk, used.drive, home.folder);
}

/// Nothing while nobody can say so, such as when a drive is out.
std::optional<SpareCopies::Gone> SpareCopies::goneFrom(const std::vector<UsedFolder>& places,
                                                       const std::string& changedHere)
{
    const UsedFolder& used = places.front();
    const auto [songs, isComplete] = songsBelow(disk, copiesOf(used.mark));
    if (!isComplete)
        return std::nullopt;
    Gone gone{.used = used, .lost = {}, .missing = {}, .isUnsure = false};
    if (songs.empty())
        return gone;
    FolderNote noteThere; // Another home folder can be in its place, or the same one without its note.
    if (!used.isThere) {
        const bool canTell = isDeleted(disk, used.home.folder) ||
                             (disk.look(used.home.folder) == Found::folder &&
                              readFolderNote(disk, used.home.folder, noteThere) == DiskResult::done);
        if (!canTell || noteThere.mark == used.mark || !canBeGone(used))
            return std::nullopt;
    }

    Songs away;
    Songs unknown;
    for (const FileInFolder& song : songs) {
        IsThere found = IsThere::no;
        for (const UsedFolder& place : places)
            found = found == IsThere::no ? isThere(place, song) : found;
        if (found == IsThere::no && song.name != changedHere)
            away.push_back(song);
        else if (found == IsThere::unknown)
            unknown.push_back(song);
        else if (found == IsThere::yes && canBeFolder(noteThere.mark) &&
                 !canBeOut(disk, used.drive, used.home.folder)) // It belongs to the folder that is there now.
            moveCopy(copiesOf(used.mark).at(song.name), copiesOf(noteThere.mark).at(song.name));
    }
    std::set<std::string> perhapsThere;
    for (const UsedFolder& place : places)
        followNewNames(place, away, perhapsThere);

    const auto isGone = [&](const FileInFolder& song) { return !perhapsThere.contains(song.name); };
    const auto rest = std::ranges::stable_partition(away, isGone);
    unknown.insert(unknown.end(), rest.begin(), rest.end());
    away.erase(rest.begin(), rest.end());

    gone.isUnsure = !unknown.empty() || (!away.empty() && !divide(songs, away, unknown, gone));
    return gone;
}

/// Those that are gone, into those that the app asks about and the others. While nobody can tell which they are, they
/// are in none of the two. False when that is because the app cannot read its own folder just now.
bool SpareCopies::divide(const Songs& songs, const Songs& away, const Songs& unknown, Gone& gone)
{
    const PutAside aside = lookIn(lostGroup);
    if (!aside.isComplete)
        return false;
    Songs before; // Nobody has answered yet, or the app was stopped before it had put all of them aside.
    for (const LostSongs& lost : aside.all) {
        if (lost.mark != gone.used.mark)
            continue;
        const FilesInHome inside = songsBelow(disk, lost.copies);
        if (!inside.isComplete)
            return false;
        std::ranges::copy(inside.files, std::back_inserter(before));
    }
    for (const std::string_view part : {songsInHome, soundsInHome, std::string_view()}) {
        const auto isInPart = [part](const FileInFolder& song) { return partOf(song) == part; };
        const auto countOf = [&](const Songs& all) { return std::ranges::count_if(all, isInPart); };
        const auto areMany = [&](auto number) {
            return 2 * (number + countOf(before)) >= countOf(songs) + countOf(before);
        };
        if (areMany(countOf(away)))
            std::ranges::copy_if(away, std::back_inserter(gone.lost), isInPart);
        else if (!areMany(countOf(away) + countOf(unknown)))
            std::ranges::copy_if(away, std::back_inserter(gone.missing), isInPart);
    }
    return true;
}

/// Another stick can have the same letter. Only the one from which the app itself runs is certain, if its number is
/// still the same: somebody has a new release there and has deleted the old one. If the stick has another letter now,
/// nobody has looked whether the folder is still on it.
bool SpareCopies::canBeGone(const UsedFolder& used)
{
    if (!isOnRemovableDrive || !isOnRemovableDrive(used.home.folder))
        return true;
    return !used.drive.empty() && numberOfDriveAround(disk, used.home.folder) == used.drive &&
           disk.numberOfDrive(home.folder) == used.drive;
}

SpareCopies::IsThere SpareCopies::isThere(const UsedFolder& used, const FileInFolder& song)
{
    const fs::path file = used.home.at(song.name);
    if (disk.look(file) != Found::file) {
        // Before macOS 14, a file that is only in iCloud has such a name.
        const fs::path placeholder = file.parent_path() / pathOf("." + textOf(file.filename()) + ".icloud");
        if (disk.look(placeholder) == Found::file)
            return used.isThere ? IsThere::yes : IsThere::unknown;
        const bool isGone = isFileDeleted(disk, file) && isFileDeleted(disk, placeholder);
        return isGone ? IsThere::no : IsThere::unknown;
    }
    if (used.isThere)
        return IsThere::yes;
    Checksum there;
    Checksum copy;
    if (disk.isOnlyInCloud(file) || disk.checksum(file, there) != DiskResult::done ||
        disk.checksum(copiesOf(used.mark).at(song.name), copy) != DiskResult::done)
        return IsThere::unknown;
    return there == copy ? IsThere::yes : IsThere::no;
}

/// Somebody has given these another name, or has put them into another folder in there. Then their copies follow. While
/// something in there cannot be read, those that were not found are perhaps still there.
void SpareCopies::followNewNames(const UsedFolder& used, Songs& away, std::set<std::string>& perhapsThere)
{
    if (away.empty() || isDeleted(disk, used.home.folder))
        return;
    const auto [songs, isComplete] = allSongsAt(disk, used.home);
    const SongsByContent there(disk, used.home, songs);
    const HomeOfSongs copies = copiesOf(used.mark);
    // Nobody can read one that is only in the cloud, but with another name it still has its size and its date.
    const auto nameInCloud = [&](const FileInFolder& song) {
        const auto size = disk.sizeOf(copies.at(song.name));
        const auto found = std::ranges::find_if(songs, [&](const FileInFolder& each) {
            const fs::path file = used.home.at(each.name);
            return size && song.changed && each.changed == song.changed && disk.isOnlyInCloud(file) &&
                   disk.sizeOf(file) == size;
        });
        return found == songs.end() ? std::string() : found->name;
    };
    Songs rest;
    for (const FileInFolder& song : away) {
        const auto [equal, isInCloud, isCertain] = there.findEqual(copies.at(song.name));
        std::string name = equal;
        if (name.empty())
            name = nameInCloud(song);
        if (!name.empty()) { // If it does not work, the next look finds it again.
            moveCopy(copies.at(song.name), copies.at(name));
            perhapsThere.erase(song.name);
            continue;
        }
        rest.push_back(song);
        if (!isComplete || !isCertain)
            perhapsThere.insert(song.name);
    }
    away = std::move(rest);
}

/// False when it did not work for all of them. The next call goes on.
bool SpareCopies::putAside(const Gone& gone)
{
    const LostSongs from{.home = gone.used.home,
                         .mark = gone.used.mark,
                         .turn = gone.used.turn,
                         .isHomeThere = gone.used.isThere,
                         .drive = gone.used.drive,
                         .missingSince = {},
                         .copies = copiesOf(gone.used.mark)};
    const auto moveAll = [&](const Songs& songs, const std::string& missingSince) {
        return std::ranges::all_of(songs, [&](const auto& song) { return moveAside(from, song, missingSince); });
    };
    return putThoseFromBefore(gone) && giveUpMissing(gone) && moveAll(gone.lost, {}) &&
           moveAll(gone.missing, textOf(today()));
}

/// Songs that were missing already are part of the question, as long as their copies are there. They go first: if the
/// app is stopped, or if it cannot read all of them just now, the next look finds the others again and goes on.
bool SpareCopies::putThoseFromBefore(const Gone& gone)
{
    if (gone.lost.empty())
        return true;
    const PutAside missing = lookIn(missingGroup);
    if (!missing.isComplete)
        return false;
    for (const LostSongs& before : missing.all) {
        if (before.mark != gone.used.mark)
            continue;
        LostSongs from = before;
        from.turn = gone.used.turn;
        from.isHomeThere = gone.used.isThere;
        from.drive = gone.used.drive;
        const FilesInHome inside = songsBelow(disk, before.copies);
        if (!inside.isComplete)
            return false;
        for (const FileInFolder& song : inside.files) {
            const auto isInThisPart = [&](const FileInFolder& each) { return partOf(each) == partOf(song); };
            if (gone.used.isThere && std::ranges::none_of(gone.lost, isInThisPart))
                continue;
            Checksum content;
            if (disk.checksum(before.copies.at(song.name), content) != DiskResult::done)
                return false;
            constexpr std::size_t anyTurn = 1;
            if (given.why(content, anyTurn) != GivenUp::Why::missing) // It is an old state.
                continue;
            if (!moveAside(from, song, {}))
                return false;
            // Not before that, or the next try would take it for an old state.
            static_cast<void>(given.isBack(content));
        }
    }
    return true;
}

bool SpareCopies::giveUpMissing(const Gone& gone)
{
    std::set<Checksum> contents;
    for (const FileInFolder& song : gone.missing) {
        const fs::path copy = copiesOf(gone.used.mark).at(song.name);
        Checksum content;
        if (disk.checksum(copy, content) == DiskResult::done)
            contents.insert(content);
        else if (!isFileDeleted(disk, copy)) // An earlier call has moved it already.
            return false;
    }
    return given.add(contents, GivenUp::Why::missing, gone.used.turn);
}

/// Without a date, the app asks about them.
bool SpareCopies::moveAside(const LostSongs& from, const FileInFolder& song, const std::string& missingSince)
{
    const auto move = [&](const fs::path& to) {
        const fs::path copy = from.copies.at(song.name);
        const DiskResult moved = disk.rename(copy, to);
        const bool wasMovedBefore = moved == DiskResult::missing && isFileDeleted(disk, copy);
        return wasMovedBefore ? DiskResult::done : moved;
    };
    return putIntoGroup(from, song.name, missingSince, move) == DiskResult::done;
}

/// `put` puts it there, or says that the name is taken.
DiskResult SpareCopies::putIntoGroup(const LostSongs& from, const std::string& name, const std::string& missingSince,
                                     const std::function<DiskResult(const fs::path& to)>& put)
{
    DiskResult result = DiskResult::taken; // Such as from an earlier time that this folder was gone.
    for (int number = 1; result == DiskResult::taken && number <= mostTimesLost; ++number) {
        const std::string count = std::to_string(number);
        const fs::path place = missingSince.empty()
                                   ? folder / lostGroup / (from.mark + "-" + count)
                                   : folder / missingGroup / (missingSince + (number == 1 ? "" : " " + count));
        const HomeOfSongs aside{place, true};
        result = describe(aside, from, missingSince);
        if (result == DiskResult::done)
            result = disk.makeFolder(aside.at(folderOfName(name)));
        if (result == DiskResult::done)
            result = put(aside.at(name));
    }
    return result;
}

/// taken when that place has songs from another folder.
DiskResult SpareCopies::describe(const HomeOfSongs& aside, const LostSongs& from, const std::string& missingSince)
{
    NoteLine line;
    line.add("home", textOf(from.home.folder)).add("mark", from.mark);
    if (from.home.isOnlyOurs)
        line.add("onlyOurs", "yes");
    if (from.isHomeThere)
        line.add("homeIsThere", "yes");
    if (missingSince.empty())
        line.add("turn", std::to_string(from.turn));
    else
        line.add("missingSince", missingSince);
    if (missingSince.empty() && !from.drive.empty())
        line.add("drive", from.drive);
    const std::string text = line.finish();
    const fs::path where = aside.folder / whereName;
    std::string there;
    const DiskResult read = disk.read(where, longestNote, there);
    if (read == DiskResult::done)
        return there == text ? DiskResult::done : DiskResult::taken;
    if (!isFileDeleted(disk, where)) // It can belong to another folder, so nothing may take its place.
        return read;
    const DiskResult noted = missingSince.empty() ? copyNote(copiesOf(from.mark), aside) : DiskResult::missing;
    return noted == DiskResult::done || noted == DiskResult::missing ? put(where, text, {}) : noted;
}

std::vector<LostSongs> SpareCopies::allIn(std::string_view group)
{
    return lookIn(group).all;
}

/// The one with the newest song comes first.
SpareCopies::PutAside SpareCopies::lookIn(std::string_view group)
{
    const HomeOfSongs place{folder / group, true};
    std::vector<std::string> names;
    // Windows says the same about a folder that is not there and a drive that is out. So look at the folder itself.
    const bool isListed = disk.listFolders(place.folder, names) == DiskResult::done;
    PutAside found{.all = {}, .isComplete = isListed || isDeleted(disk, place.folder)};
    std::vector<std::pair<FileInFolder, LostSongs>> all;
    for (const std::string& name : names) {
        LostSongs lost;
        lost.copies = {place.at(name), true};
        std::string text;
        const fs::path where = lost.copies.folder / whereName;
        const bool isRead = disk.read(where, longestNote, text) == DiskResult::done;
        found.isComplete = found.isComplete && (isRead || isFileDeleted(disk, where));
        for (const auto& line : linesOfNote(text))
            for (const auto& [key, value] : line) {
                if (key == "home")
                    lost.home.folder = pathOf(value);
                if (key == "mark")
                    lost.mark = value;
                if (key == "turn")
                    lost.turn = numberIn<std::size_t>(value);
                if (key == "drive")
                    lost.drive = value;
                if (key == "missingSince")
                    lost.missingSince = value;
                lost.home.isOnlyOurs = lost.home.isOnlyOurs || key == "onlyOurs";
                lost.isHomeThere = lost.isHomeThere || key == "homeIsThere";
            }
        const auto [songs, areAll] = songsBelow(disk, lost.copies);
        found.isComplete = found.isComplete && areAll;
        if (!songs.empty() && !lost.home.folder.empty() && canBeFolder(lost.mark))
            all.emplace_back(*std::ranges::min_element(songs, isNewer), std::move(lost));
    }
    std::ranges::sort(all, isNewer, &std::pair<FileInFolder, LostSongs>::first);
    for (auto& [newest, lost] : all)
        found.all.push_back(std::move(lost));
    return found;
}

// Bringing them back

std::optional<std::vector<std::string>> SpareCopies::marksOfLost()
{
    const PutAside aside = lookIn(lostGroup);
    if (!aside.isComplete)
        return std::nullopt;
    std::vector<std::string> marks;
    for (const LostSongs& lost : aside.all)
        if (std::ranges::find(marks, lost.mark) == marks.end())
            marks.push_back(lost.mark);
    return marks;
}

bool SpareCopies::isDoneWith(const std::string& mark)
{
    if (unreadableList())
        return false;
    const PutAside aside = lookIn(lostGroup);
    return aside.isComplete && std::ranges::none_of(aside.all, [&](const LostSongs& lost) {
        return lost.mark == mark && !withoutQuestion.contains(lost.copies.folder);
    });
}

bool SpareCopies::mustLookAgainAt(const UsedFolder& gone)
{
    if (!canBeFolder(gone.mark) || !canBeGone(gone))
        return false;
    const auto [songs, isComplete] = songsBelow(disk, copiesOf(gone.mark));
    const bool areSomeLeft = !isComplete || !songs.empty();
    hasLooked = hasLooked && !areSomeLeft;
    return areSomeLeft;
}

/// Everything else that cannot be read could tell what somebody has deleted there.
bool SpareCopies::areOnlySongs(const HomeOfSongs& copies, const std::vector<NotBrought>& all)
{
    return !all.empty() && std::ranges::all_of(all, [&](const NotBrought& each) {
        const auto name = nameInHome(disk, copies.folder, each.file);
        return name && isSongOrSound({*name, {}});
    });
}

std::optional<SongsToBringBack> SpareCopies::nextToBringBack(const GoOn& goOn, const std::string& onlyWithMark)
{
    const auto locked = lock();
    if (!locked || unreadableList())
        return std::nullopt;
    BringOver over(disk, home, user, goOn);
    endListWithoutCopies(over);
    PutAside aside = lookIn(lostGroup);
    if (!aside.isComplete)
        return std::nullopt;
    for (LostSongs& lost : aside.all) {
        if (!onlyWithMark.empty() && lost.mark != onlyWithMark)
            continue;
        withoutQuestion.erase(lost.copies.folder);
        if (!takeOutThoseWithoutQuestion(lost))
            return std::nullopt;
        if (!hasSongs(lost.copies)) { // All of them are in their place, also if the app could not note that.
            endListWithoutCopies(over);
            continue;
        }
        const auto look = [&] { return over.lookAt(lost.copies, true, Known::comesBack); };
        SongsElsewhere found = look();
        if (found.from.folder != lost.copies.folder)
            continue; // An earlier start has not finished with another folder. That one comes first.
        const bool canCome = found.next == SongsElsewhere::Next::bring || !found.files.empty();
        if (!canCome && areOnlySongs(lost.copies, found.notReadable)) {
            if (!over.rememberWithoutUnread(lost.copies) || (goOn && !goOn()))
                return std::nullopt;
            withoutQuestion.insert(lost.copies.folder);
            continue;
        }
        if (found.next == SongsElsewhere::Next::remember) {
            over.remember(lost.copies);
            found = look();
        }
        if (goOn && !goOn())
            return std::nullopt;
        const bool isAgreed = found.next == SongsElsewhere::Next::bring;
        if (isAgreed || found.next == SongsElsewhere::Next::ask) {
            auto [songs, isComplete] = songsBelow(disk, lost.copies);
            if (!isComplete || hasOneGivenUp(found, lost)) // Something could not be read a moment ago, or cannot now.
                return std::nullopt;
            std::erase_if(songs, [&](const FileInFolder& song) {
                return std::ranges::find(found.files, song.name) == found.files.end();
            });
            if (songs.empty() && !found.files.empty()) // They cannot be listed any more.
                return std::nullopt;
            std::ranges::sort(songs, isNewer);
            return SongsToBringBack{std::move(lost), std::move(songs), std::move(found), isAgreed};
        }
        if (!found.isSettled) // An older folder could still have a song that somebody has deleted in this one.
            return std::nullopt;
        handOver(lost, {}); // All of them are here.
        withoutQuestion.insert(lost.copies.folder); // Also if some copies could not get their new place.
    }
    return std::nullopt;
}

/// One that takeOutThoseWithoutQuestion() could not read, and that can be read now.
bool SpareCopies::hasOneGivenUp(const SongsElsewhere& found, const LostSongs& lost) const
{
    return std::ranges::any_of(found.files, [&](const std::string& name) {
        const auto asked = found.asked.files.find(name);
        return asked != found.asked.files.end() && isGivenUp(asked->second, lost);
    });
}

/// False when something has to stay that nobody should be asked about. These are only put aside, because somebody can
/// have deleted the same song in another home folder.
bool SpareCopies::takeOutThoseWithoutQuestion(const LostSongs& lost)
{
    const auto [songs, isComplete] = songsBelow(disk, lost.copies);
    if (!isComplete)
        return false;
    for (const FileInFolder& song : songs) {
        const fs::path copy = lost.copies.at(song.name);
        Checksum content;
        if (disk.checksum(copy, content) != DiskResult::done)
            continue;
        if (isInItsPlace(lost, song))
            moveCopy(copy, copiesOf(lost.mark).at(song.name));
        else if (isGivenUp(content, lost) && !moveAside(lost, song, textOf(today())))
            return false;
    }
    return true;
}

/// Somebody has deleted it in the app, or it is missing from a home folder that was used later. If it was missing from
/// this one, that does not count any more: since then the whole folder is gone, and it is part of the question.
bool SpareCopies::isGivenUp(const Checksum& content, const LostSongs& lost) const
{
    return given.why(content, lost.turn) == GivenUp::Why::deleted || given.why(content, lost.turn + 1).has_value();
}

/// Such as from the Recycle Bin, or because somebody has moved the folder back.
bool SpareCopies::isInItsPlace(const LostSongs& lost, const FileInFolder& song)
{
    const fs::path file = lost.home.at(song.name);
    const fs::path copy = lost.copies.at(song.name);
    const auto size = disk.sizeOf(file);
    return size && size == disk.sizeOf(copy) && (disk.isOnlyInCloud(file) || areEqual(disk, file, copy));
}

BroughtBack SpareCopies::bringBack(const SongsToBringBack& songs, const GoOn& goOn)
{
    const LostSongs& lost = songs.lost;
    BringOver over(disk, home, user, goOn);
    BroughtBack end;
    end.from = lost.copies.folder;
    if (hasSongs(lost.copies))
        end = {over.bring(songs.found, Known::comesBack)};
    if (end.anotherIsAtIt)
        return end;
    if (!hasSongs(lost.copies)) {
        end.anotherWasFirst = true;
        end.missing.clear();
        endListWithoutCopies(over);
        return end;
    }
    if (!end.missing.empty() || end.stoppedBy)
        end.missing = notBack(songs, end);
    if (!end.isComplete || end.from != lost.copies.folder)
        return end;
    const auto locked = lock();
    if (locked && homes.isInUse(home)) // If they stay, the next start finds that all of them are here.
        handOver(lost, end);
    return end;
}

/// Also when they cannot be listed.
bool SpareCopies::hasSongs(const HomeOfSongs& copies)
{
    const auto [songs, isComplete] = songsBelow(disk, copies);
    return !songs.empty() || !isComplete;
}

/// The app was stopped while songs came back, and then another copy of the app has brought them back or deleted them.
void SpareCopies::endListWithoutCopies(BringOver& over)
{
    FolderNote note;
    if (readFolderNote(disk, home.folder, note) != DiskResult::done || !note.unfinished)
        return;
    const SongsElsewhere found = over.lookAt(home, true, Known::comesBack);
    if (nameInHome(disk, folder / lostGroup, found.from.folder) && !hasSongs(found.from))
        static_cast<void>(over.leaveThere(found));
}

/// Each song from the question that is not here, and why. Nobody knows any other file or folder in the app's private
/// folder.
std::vector<NotBrought> SpareCopies::notBack(const SongsToBringBack& songs, const BroughtOver& end)
{
    FolderNote note;
    static_cast<void>(readFolderNote(disk, home.folder, note)); // If that fails, the songs themselves say it.
    const SongsByContent here(disk, home, songsAt(disk, home));
    const auto isHere = [&](const std::string& name) {
        const auto hasCome = [&](const NewName& each) {
            return each.wanted == name && disk.look(home.at(each.got)) == Found::file;
        };
        const auto asked = songs.found.asked.files.find(name);
        return (note.unfinished && std::ranges::any_of(note.unfinished->names, hasCome)) ||
               (asked != songs.found.asked.files.end() && !here.nameOf(asked->second).empty());
    };
    std::vector<NotBrought> all;
    for (const FileInFolder& song : songs.songs) {
        if (isHere(song.name))
            continue;
        const fs::path copy = songs.lost.copies.at(song.name);
        const auto told = std::ranges::find(end.missing, copy, &NotBrought::file);
        all.push_back(told != end.missing.end()
                          ? *told
                          : NotBrought{copy, end.stoppedBy ? *end.stoppedBy : end.missing.front().why, {}});
    }
    return all;
}

/// The copies of songs that are here are now those of the songs here. Any others stay until the app has asked about
/// them, and so do those that cannot get their new place yet or whose song here cannot be read. The next start tries
/// that again. If the lost folder can still be on a drive that is out, it keeps the copies about which nobody was
/// asked.
void SpareCopies::handOver(const LostSongs& lost, const BroughtOver& end)
{
    const std::string mark = markOf(disk, home.folder);
    const bool canBeThere = canBeOut(disk, lost.drive, lost.home.folder);
    const FilesInHome songsHere = allSongsAt(disk, home);
    const SongsByContent here(disk, home, songsHere.files);
    for (const FileInFolder& song : songsBelow(disk, lost.copies).files) {
        const fs::path copy = lost.copies.at(song.name);
        const auto got = std::ranges::find(end.newNames, song.name, &NewName::wanted);
        const std::string& name = got == end.newNames.end() ? song.name : got->got;
        Checksum content;
        if (disk.checksum(copy, content) != DiskResult::done)
            continue;
        Checksum there;
        const bool isRead = disk.checksum(home.at(name), there) == DiskResult::done;
        const auto equal = here.find(content);
        const bool hasCome = end.contents.contains(content) && disk.look(home.at(name)) == Found::file;
        const bool cannotBeReadYet = equal.name.empty() && hasCome && !isRead; // Another program can have it.
        const std::string nameHere = (isRead && there == content) || cannotBeReadYet ? name : equal.name;
        const bool canTell = equal.isCertain && songsHere.isComplete;
        if (nameHere.empty() && hasCome && canTell) // Somebody has changed it since then, so this is an old state.
            moveAside(lost, song, textOf(today()));
        if (!nameHere.empty() && canBeThere && !end.contents.contains(content))
            moveCopy(copy, copiesOf(lost.mark).at(song.name));
        else if (!nameHere.empty() && canBeFolder(mark))
            moveCopy(copy, copiesOf(mark).at(nameHere));
    }
    removeEmptyGroups();
}

DiskResult SpareCopies::drop(const SongsToBringBack& songs)
{
    const LostSongs& lost = songs.lost;
    const auto locked = lock();
    if (!locked)
        return isAnotherAtWork ? DiskResult::inUse : DiskResult::failed;
    // This also ends a list that an earlier start has begun, but not one of another folder.
    BringOver over(disk, home, user);
    if (over.lookAt(lost.copies, true, Known::comesBack).from.folder == lost.copies.folder)
        if (const auto why = over.leaveThere(songs.found).notNoted)
            return *why;
    const FilesInHome songsHere = allSongsAt(disk, home);
    const SongsByContent here(disk, home, songsHere.files);
    std::set<Checksum> contents; // Only of those that the question has shown.
    for (const FileInFolder& song : songs.songs)
        if (const auto shown = songs.found.asked.files.find(song.name); shown != songs.found.asked.files.end())
            contents.insert(shown->second);
    std::erase_if(contents, [&](const Checksum& each) { return !here.nameOf(each).empty(); }); // It is back already.
    const auto [copies, isComplete] = songsBelow(disk, lost.copies);
    std::map<fs::path, Checksum> toDelete;
    std::set<Checksum> stay; // Nobody can read these just now, so the app asks about them again.
    for (const FileInFolder& song : copies) {
        const fs::path copy = lost.copies.at(song.name);
        Checksum content;
        if (disk.checksum(copy, content) == DiskResult::done) {
            if (contents.contains(content))
                toDelete.emplace(copy, content);
        } else if (!isFileDeleted(disk, copy)) {
            const auto shown = songs.found.asked.files.find(song.name);
            stay.insert(shown == songs.found.asked.files.end() ? Checksum() : shown->second);
        }
    }
    // Only what is really there to be deleted. If the app noted one that it could not list, it would never ask again.
    std::set<Checksum> deleted;
    for (const auto& [copy, content] : toDelete)
        if (!stay.contains(content) && songsHere.isComplete && here.canHave(content) == false) // It may be back.
            deleted.insert(content);
    if (!given.add(deleted, GivenUp::Why::deleted, lost.turn))
        return DiskResult::failed;
    bool areGone = isComplete && stay.empty();
    for (const auto& [copy, content] : toDelete) {
        if (isGone(disk.remove(copy)))
            continue;
        areGone = false; // The app says that it asks again.
        static_cast<void>(given.isBack(content));
    }
    removeEmptyGroups();
    return areGone ? DiskResult::done : DiskResult::failed;
}

/// What says where they were goes last, so that the app still knows it if some of them stay.
void SpareCopies::removeEmptyGroups()
{
    for (const std::string_view group : {lostGroup, missingGroup}) {
        const HomeOfSongs place{folder / group, true};
        std::vector<std::string> names;
        static_cast<void>(disk.listFolders(place.folder, names));
        for (const std::string& name : names) {
            const HomeOfSongs each{place.at(name), true};
            const auto [songs, isComplete] = songsBelow(disk, each);
            if (!songs.empty() || !isComplete)
                continue;
            static_cast<void>(disk.remove(noteIn(each.folder)));
            static_cast<void>(disk.remove(each.folder / whereName));
            removeEmptyFolders(disk, each.folder);
        }
    }
}

// Making the copies fit the songs

void SpareCopies::tidy(const GoOn& goOn)
{
    const auto locked = lock();
    if (!locked || !areAllAside())
        return;
    addMissing(goOn);
    if (goOn && !goOn())
        return;
    if (removesByItself) {
        removeOldMissing();
        removeThoseWithoutRoom();
    }
    removeEmptyGroups();
}

/// Songs that were brought here, or that somebody has put here by hand. No more than there is room for. When the app is
/// on a stick, the computer may belong to somebody else, so it gets only what is saved there.
void SpareCopies::addMissing(const GoOn& goOn)
{
    if (isOnRemovableDrive && isOnRemovableDrive(home.folder))
        return;
    const Songs songs = songsAt(disk, home);
    if (songs.empty())
        return;
    const auto use = [&](const std::string& name) { return homes.savedIn(home, home.at(name)); };
    if (!homes.isHere(home)) // It can still have the mark of the folder from which somebody has copied it.
        return;
    FolderNote note;
    const auto turn = turnOf(markOf(disk, home.folder));
    if (!turn || (*turn == 0 && !use(songs.front().name)) ||
        readFolderNote(disk, home.folder, note) != DiskResult::done || !canBeFolder(note.mark) ||
        copyNote(home, copiesOf(note.mark)) != DiskResult::done)
        return;

    std::map<fs::path, Copy> there;
    for (const Copy& copy : keptCopies())
        there.emplace(copy.file, copy);
    std::vector<Copy> news;
    for (const FileInFolder& song : songs) {
        const fs::path file = home.at(song.name);
        const fs::path copy = copiesOf(note.mark).at(song.name);
        const auto size = disk.sizeOf(file).value_or(0);
        const auto last = there.find(copy);
        const bool isTheSame =
            last != there.end() && song.changed && last->second.changed == song.changed && last->second.size == size;
        if (isTheSame || size > mostBytes || disk.isOnlyInCloud(file)) // Then the last copy stays.
            continue;
        news.push_back({.kind = isSong(song) ? Copy::Kind::song : Copy::Kind::sound,
                        .file = copy,
                        .size = size,
                        .missingSince = {},
                        .changed = song.changed,
                        .nameAtHome = song.name});
    }
    for (const Copy& copy : newOnesWithRoom(std::move(news))) // If one fails, the next start tries again.
        if (!goOn || goOn())
            static_cast<void>(copySong(copy.nameAtHome, copy.changed, note));
}

/// Those that are back, and those that have been missing for too long.
void SpareCopies::removeOldMissing()
{
    const HomeOfSongs kept{folder / keptGroup, true};
    const SongsByContent there(disk, kept, songsBelow(disk, kept).files);
    const auto isBack = [&](const fs::path& copy) { // While it is given up, only another home folder has it.
        Checksum content;
        constexpr std::size_t anyTurn = 1;
        return !there.findEqual(copy).name.empty() && disk.checksum(copy, content) == DiskResult::done &&
               given.why(content, anyTurn) != GivenUp::Why::missing;
    };
    for (const LostSongs& missing : allIn(missingGroup)) {
        const auto since = dayIn(missing.missingSince);
        const bool isOld = since && *since + longestMissing <= today();
        for (const FileInFolder& song : songsBelow(disk, missing.copies).files)
            if (const fs::path copy = missing.copies.at(song.name); isOld || isBack(copy))
                static_cast<void>(disk.remove(copy));
    }
}

std::vector<SpareCopies::Copy> SpareCopies::keptCopies()
{
    std::vector<Copy> copies;
    const HomeOfSongs kept{folder / keptGroup, true};
    for (const FileInFolder& song : songsBelow(disk, kept).files)
        copies.push_back(copyAt(kept, song, isSong(song) ? Copy::Kind::song : Copy::Kind::sound));
    return copies;
}

std::vector<SpareCopies::Copy> SpareCopies::allCopies()
{
    std::vector<Copy> copies = keptCopies();
    const auto add = [&](const HomeOfSongs& place, Copy::Kind kind, const std::string& since) {
        for (const FileInFolder& song : songsBelow(disk, place).files) {
            copies.push_back(copyAt(place, song, kind));
            copies.back().missingSince = since;
        }
    };
    add({folder / lostGroup, true}, Copy::Kind::lost, {});
    for (const LostSongs& missing : allIn(missingGroup))
        add(missing.copies, Copy::Kind::missing, missing.missingSince);
    return copies;
}

SpareCopies::Copy SpareCopies::copyAt(const HomeOfSongs& place, const FileInFolder& song, Copy::Kind kind)
{
    return {.kind = kind,
            .file = place.at(song.name),
            .size = disk.sizeOf(place.at(song.name)).value_or(0),
            .missingSince = {},
            .changed = song.changed,
            .nameAtHome = {}};
}

/// The app still has to ask about the lost ones, so they always stay. Then come those that are missing, because there
/// is no other copy of them. Songs come before sounds, because a song has the sounds that it uses. The newest ones come
/// first.
bool SpareCopies::isWorthMore(const Copy& one, const Copy& other)
{
    const auto worth = [](const Copy& copy) { return std::tie(copy.kind, copy.missingSince, copy.changed); };
    return worth(one) > worth(other);
}

/// A copy that is too large keeps no smaller one away.
std::vector<SpareCopies::Copy> SpareCopies::thoseWithRoom(std::vector<Copy> copies) const
{
    std::ranges::sort(copies, isWorthMore);
    std::vector<Copy> stay;
    std::uint64_t bytes = 0;
    for (Copy& copy : copies)
        if (copy.kind == Copy::Kind::lost || bytes + copy.size <= mostBytes) {
            bytes += copy.size;
            stay.push_back(std::move(copy));
        }
    return stay;
}

/// Those that are to be copied, out of these.
std::vector<SpareCopies::Copy> SpareCopies::newOnesWithRoom(std::vector<Copy> news)
{
    std::map<fs::path, Copy> all;
    for (Copy& copy : removesByItself ? allCopies() : keptCopies())
        all.emplace(copy.file, copy);
    if (!removesByItself)
        return newOnesBesideTheOthers(std::move(news), all);
    for (Copy& copy : news)
        all.insert_or_assign(copy.file, std::move(copy));
    std::vector<Copy> wanted;
    for (auto& [file, copy] : all)
        wanted.push_back(std::move(copy));
    std::vector<Copy> withRoom = thoseWithRoom(std::move(wanted));
    std::erase_if(withRoom, [](const Copy& copy) { return copy.nameAtHome.empty(); });
    return withRoom;
}

/// All that are there stay. The ones that were put aside do not count: nobody can say when they go.
std::vector<SpareCopies::Copy> SpareCopies::newOnesBesideTheOthers(std::vector<Copy> news,
                                                                   const std::map<fs::path, Copy>& there)
{
    std::uint64_t bytes = 0;
    for (const auto& [file, copy] : there)
        bytes += copy.size;
    missingRoom.reset();
    removeOldMessage(bytes);
    std::ranges::sort(news, isWorthMore);
    std::vector<Copy> withRoom;
    for (Copy& copy : news) {
        const auto last = there.find(copy.file);
        if (!fits(copy.size, last == there.end() ? 0 : last->second.size, bytes))
            continue;
        withRoom.push_back(std::move(copy));
    }
    return withRoom;
}

bool SpareCopies::hasRoomFor(const fs::path& copy, std::uint64_t size)
{
    std::uint64_t bytes = 0;
    std::uint64_t last = 0;
    for (const Copy& each : keptCopies()) {
        bytes += each.size;
        last = each.file == copy ? each.size : last;
    }
    removeOldMessage(bytes);
    return fits(size, last, bytes);
}

/// Whether a copy has room in the place of the last one. If so, it counts from now on.
bool SpareCopies::fits(std::uint64_t size, std::uint64_t last, std::uint64_t& bytes)
{
    if (bytes - last + size <= mostBytes) {
        bytes = bytes - last + size;
        return true;
    }
    const std::uint64_t more = size - std::min(size, last);
    missingRoom = std::min(missingRoom.value_or(more), more);
    return false;
}

/// The last message was about a copy that needed so many bytes. When it would have room now, the next message is a new
/// one, whatever has made that room.
void SpareCopies::removeOldMessage(std::uint64_t bytes)
{
    const auto isRoomFor = [&](std::uint64_t others) { return bytes + others <= mostBytes; };
    if (missingRoom && isRoomFor(*missingRoom))
        missingRoom.reset();
    std::string told;
    constexpr std::size_t longestNumber = 20;
    if (disk.read(folder / toldName, longestNumber, told) == DiskResult::done &&
        isRoomFor(numberIn<std::uint64_t>(told)))
        static_cast<void>(disk.remove(folder / toldName));
}

bool SpareCopies::mustTellOfNoRoom()
{
    return missingRoom && disk.look(folder / toldName) == Found::nothing;
}

void SpareCopies::toldOfNoRoom()
{
    if (const auto locked = lock(); locked && missingRoom) // If it fails, the next start says it again.
        static_cast<void>(writeNewFile(disk, folder / toldName, std::to_string(*missingRoom)));
}

void SpareCopies::removeThoseWithoutRoom()
{
    const std::vector<Copy> all = allCopies();
    std::set<fs::path> stay;
    for (const Copy& copy : thoseWithRoom(all))
        stay.insert(copy.file);
    for (const Copy& copy : all)
        if (!stay.contains(copy.file))
            static_cast<void>(disk.remove(copy.file));
}

// While the app runs

bool SpareCopies::keep(const fs::path& song, const std::optional<Checksum>& replaced,
                       const std::optional<Checksum>& content, const HomeThen& then)
{
    const auto name = nameInHome(disk, home.folder, song);
    if (!name || !isSongOrSound({*name, {}})) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "path/type skipped");
        return true;
    }
    const auto evaluated = [this](bool ok, std::string_view reason) {
        if (!ok)
            spareDiagnostic::record(disk, spareDiagnostic::worker, reason);
        return ok;
    };
    if (!evaluated(isStillIn(disk, home.folder, song, then) != IsSame::no, "home or drive differs"))
        return false;
    const auto locked = lock(*name);
    if (!locked || !evaluated(areAllAside(), "pending copies not aside") ||
        !evaluated(lookAgain(*name), "could not finish looking for used homes") ||
        !evaluated(isOfAnotherCopy ? homes.savedInOther(home, song) : homes.savedIn(home, song),
                   "could not note used home"))
        return false;
    FolderNote note;
    const auto noted = readFolderNote(disk, home.folder, note);
    if (noted != DiskResult::done) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "home/<note> could not read", static_cast<int>(noted));
        return false;
    }
    if (!canBeFolder(note.mark)) {
        spareDiagnostic::record(disk, spareDiagnostic::worker, "invalid home mark skipped");
        return true;
    }
    const auto changed = dateOf(disk, home.at(*name));
    const auto copiedNote = copyNote(home, copiesOf(note.mark));
    spareDiagnostic::record(disk, spareDiagnostic::worker, "Spare/<note> copy result", static_cast<int>(copiedNote));
    if (copiedNote != DiskResult::done)
        return false;
    const Copied copied = copySong(*name, changed, note, SavedNow{replaced, content});
    if (copied == Copied::notNow || (copied == Copied::yes && !clearPlaceFor(*name, note.mark)))
        return false;
    if (removesByItself)
        removeThoseWithoutRoom();
    return true;
}

bool SpareCopies::forget(const fs::path& song, const std::optional<Checksum>& content,
                         const std::optional<HomeThen>& then)
{
    const auto name = nameInHome(disk, home.folder, song);
    if (!name)
        return true;
    if (then && isStillIn(disk, home.folder, song, *then) != IsSame::yes)
        return false;
    const auto locked = lock(*name); // It is gone on purpose, so nobody asks about it.
    Checksum there;
    const bool isThere = disk.checksum(home.at(*name), there) == DiskResult::done && there == content;
    FolderNote note;
    if (!locked || isThere || !homes.isHere(home, isOfAnotherCopy) ||
        readFolderNote(disk, home.folder, note) != DiskResult::done ||
        (content && !giveUpDeleted(*content, note)) || !areAllAside())
        return false;
    // Somebody can have saved another one with this name since then.
    const Found now = disk.look(home.at(*name));
    if (!canBeFolder(note.mark) || now == Found::file)
        return true;
    if (now == Found::unreachable && !isFileDeleted(disk, home.at(*name))) // Nobody can say so.
        return false;
    const HomeOfSongs copies = copiesOf(note.mark);
    const fs::path copy = copies.at(*name);
    return finishPut(copy) && (isFileDeleted(disk, copy) || keepOldState(*name, note.mark)) &&
           (isFileDeleted(disk, noteIn(copies.folder)) || copyNote(home, copies) == DiskResult::done);
}

bool SpareCopies::giveUpDeleted(const Checksum& content, const FolderNote& note)
{
    if (!note.known.contains(content) &&
        addToFolderNote(disk, home.folder, knownLine({}, {content})) != DiskResult::done)
        return false;
    const auto isStillHere = canBeAtHome(content);
    if (isStillHere != false) // While nobody can tell, the app tries again later.
        return isStillHere.has_value();
    auto turn = turnOf(note.mark);
    if (turn == 0 && homes.isInUse(home)) // Nothing was saved here before.
        turn = turnOf(markOf(disk, home.folder));
    return turn && *turn != 0 && given.add({content}, GivenUp::Why::deleted, *turn);
}

} // namespace iconsequence
