#include "songfile/storage/SpareCopies.h"

#include "songfile/format/FileKind.h"
#include "songfile/format/FileLimits.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/NoteLines.h"
#include "songfile/storage/Places.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

// Names in the private folder. No name may change once a release has written it.
constexpr std::string_view keptFolder = "kept";
constexpr std::string_view lostFolder = "lost";
constexpr std::string_view whereName = "where";
constexpr std::string_view nextEnding = ".next";
constexpr std::string_view lastEnding = ".last";

constexpr std::string_view parts[]{songsInHome, soundsInHome};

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

bool isOfKind(const FileKind& kind, const std::string& name)
{
    const std::string folder = folderOfName(name);
    return isNamedLike(kind, std::string_view(name).substr(folder.empty() ? 0 : folder.size() + 1));
}

bool isSongOrSound(const FileInFolder& file)
{
    return isOfKind(songFile, file.name) || isOfKind(soundFile, file.name);
}

/// Nothing for a file that is somewhere else in the home folder.
std::string_view partOf(const FileInFolder& file)
{
    const std::string name = withSmallLetters(file.name);
    const auto isInside = [&](std::string_view part) { return name.starts_with(withSmallLetters(part) + "/"); };
    const auto* const part = std::ranges::find_if(parts, isInside);
    return part == std::end(parts) ? std::string_view() : *part;
}

bool isIn(const fs::path& folder, const fs::path& file)
{
    return std::mismatch(folder.begin(), folder.end(), file.begin(), file.end()).first == folder.end();
}

bool isNewer(const FileInFolder& one, const FileInFolder& other)
{
    return one.changed > other.changed; // Nobody knows how old one without a time is. It counts as the oldest.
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
    : disk(usedDisk), folder(std::move(itsFolder)), home(std::move(itsHome)), user(std::move(itsUser)),
      mostBytes(limit), homes(usedDisk, folder / "homes")
{
}

void SpareCopies::start()
{
    static_cast<void>(lock());
}

/// Only one copy of the app changes something here at a time. Nothing when another one does.
std::unique_ptr<FolderLock> SpareCopies::lock()
{
    std::unique_ptr<FolderLock> taken;
    static_cast<void>(disk.makeFolder(folder)); // If that fails, there is no lock either.
    static_cast<void>(disk.lock(folder / "lock", taken));
    if (!taken)
        return taken;
    if (!hasLooked) {
        finishAll();
        hasLooked = findLostOnes();
    }
    std::erase_if(notAside, [this](const auto& lost) { return putAside(lost.first, lost.second); });
    return taken;
}

/// Before that, a change could replace the only copy of a lost song.
bool SpareCopies::areLostOnesAside() const
{
    return hasLooked && notAside.empty();
}

HomeOfSongs SpareCopies::copiesOf(const std::string& mark) const
{
    return {folder / keptFolder / mark, true};
}

/// When only Songs or Sounds was deleted, all that was in there counts as lost, also what came from an older release.
Known SpareCopies::knownFor(const LostSongs& lost)
{
    if (!lost.isHomeThere)
        return Known::staysAway;
    const std::string mark = markOf(disk, home.folder); // Somebody can have moved the folder since then.
    const bool isOurs = lost.home.folder == home.folder || (!mark.empty() && markOf(disk, lost.copies.folder) == mark) ||
                        disk.isSameFile(lost.home.folder, home.folder).value_or(false);
    return isOurs ? Known::comesBack : Known::staysAway;
}

// Files

/// Links lead out of the home folder, or to a folder that is looked at anyway.
SpareCopies::Listed SpareCopies::filesIn(const HomeOfSongs& place, const std::string& start, bool alsoInside)
{
    Listed all;
    std::vector<std::string> open{start};
    while (!open.empty()) {
        const std::string name = std::move(open.back());
        open.pop_back();
        const std::string before = name.empty() ? "" : name + "/";
        Songs files;
        std::vector<std::string> folders;
        const bool isListed = disk.list(place.at(name), files) == DiskResult::done &&
                              (!alsoInside || disk.listFolders(place.at(name), folders) == DiskResult::done);
        all.isComplete = all.isComplete && (isListed || isDeleted(disk, place.at(name)));
        for (const FileInFolder& file : files)
            all.files.push_back({before + file.name, file.changed});
        for (const std::string& each : folders)
            if (!disk.isLink(place.at(before + each)))
                open.push_back(before + each);
    }
    return all;
}

SpareCopies::Songs SpareCopies::songsIn(const HomeOfSongs& copies)
{
    Songs songs = filesIn(copies, "", true).files;
    std::erase_if(songs, std::not_fn(isSongOrSound));
    return songs;
}

SpareCopies::Songs SpareCopies::songsAtHome()
{
    Songs songs;
    for (const std::string_view part : parts)
        if (!disk.isLink(home.at(part)))
            std::ranges::move(filesIn(home, std::string(part), true).files, std::back_inserter(songs));
    FolderNote note;
    static_cast<void>(readFolderNote(disk, home.folder, note));
    for (const std::string& each : note.otherFolders)
        std::ranges::move(filesIn(home, each, false).files, std::back_inserter(songs));
    std::erase_if(songs, std::not_fn(isSongOrSound));
    std::ranges::sort(songs, isNewer);
    return songs;
}

std::optional<fs::file_time_type> SpareCopies::changedOf(const fs::path& file)
{
    Songs files;
    static_cast<void>(disk.list(file.parent_path(), files));
    const auto found = std::ranges::find(files, textOf(file.filename()), &FileInFolder::name);
    return found == files.end() ? std::nullopt : found->changed;
}

/// Replaces a file. If the app is stopped, finishPut() goes on.
DiskResult SpareCopies::put(const fs::path& file, const std::string& contents,
                            std::optional<fs::file_time_type> changed)
{
    finishPut(file);
    Checksum there;
    if (disk.checksum(file, there) == DiskResult::done && there == checksumOf(contents)) {
        if (changed)
            static_cast<void>(disk.setChanged(file, *changed));
        return DiskResult::done;
    }

    const fs::path next = with(file, nextEnding);
    const fs::path last = with(file, lastEnding);
    DiskResult result = disk.makeFolder(file.parent_path());
    if (result == DiskResult::done)
        result = writeNewFile(disk, next, contents);
    if (result != DiskResult::done)
        return result;
    if (changed) // With another date, the next start copies it again.
        static_cast<void>(disk.setChanged(next, *changed));
    const DiskResult setAside = disk.rename(file, last);
    if (setAside == DiskResult::done || setAside == DiskResult::missing)
        result = disk.rename(next, file);
    else
        result = setAside;
    finishPut(file);
    return result;
}

/// The last state goes aside only when the next one is complete. So one of the two always gets the name.
void SpareCopies::finishPut(const fs::path& file)
{
    const fs::path next = with(file, nextEnding);
    const fs::path last = with(file, lastEnding);
    if (disk.look(last) != Found::nothing && disk.look(file) == Found::nothing &&
        disk.rename(next, file) != DiskResult::done)
        static_cast<void>(disk.rename(last, file));
    if (disk.look(last) != Found::nothing && disk.look(file) != Found::file)
        return;
    static_cast<void>(disk.remove(last));
    static_cast<void>(disk.remove(next));
}

void SpareCopies::finishAll()
{
    const HomeOfSongs all{folder, true};
    std::set<fs::path> begun;
    for (const FileInFolder& file : filesIn(all, "", true).files)
        for (const std::string_view ending : {nextEnding, lastEnding})
            if (file.name.ends_with(ending))
                begun.insert(all.at(std::string_view(file.name).substr(0, file.name.size() - ending.size())));
    for (const fs::path& file : begun)
        finishPut(file);
}

DiskResult SpareCopies::copyNote(const HomeOfSongs& from, const HomeOfSongs& to)
{
    std::string note;
    const DiskResult read = disk.read(noteIn(from.folder), longestNote, note);
    return read == DiskResult::done ? put(noteIn(to.folder), note, {}) : read;
}

bool SpareCopies::copySong(const std::string& name, std::optional<fs::file_time_type> changed,
                           const HomeOfSongs& copies)
{
    std::string contents;
    const DiskResult read = disk.read(home.at(name), largestFile, contents);
    if (read == DiskResult::missing || read == DiskResult::tooBig || contents.size() > mostBytes)
        return true;
    return read == DiskResult::done && put(copies.at(name), contents, changed) == DiskResult::done;
}

// Home folders that are gone

/// False when nobody can tell yet whether songs of the home folder in use are lost.
bool SpareCopies::findLostOnes()
{
    FolderNote note;
    if (readFolderNote(disk, home.folder, note) != DiskResult::done)
        return false;
    static_cast<void>(homes.isHere(home)); // Somebody may have moved it. Then its songs are not lost.
    std::vector<UsedFolder> all = homes.newestFirst();
    all.insert(all.begin(), UsedFolder{home, note.mark, true}); // Also when the list cannot be changed just now.

    std::set<std::string> marks;
    for (const UsedFolder& used : all) {
        if (!canBeFolder(used.mark) || !marks.insert(used.mark).second)
            continue;
        const auto songs = lostSongsOf(used);
        if (!songs && used.mark == note.mark)
            return false;
        if (songs && !songs->empty())
            notAside.emplace_back(used, *songs);
    }
    return true;
}

/// The copies of songs that went with their whole folder. Nothing while nobody can say so, such as when a drive is out.
std::optional<SpareCopies::Songs> SpareCopies::lostSongsOf(const UsedFolder& used)
{
    auto [songs, isComplete] = filesIn(copiesOf(used.mark), "", true);
    if (!isComplete)
        return std::nullopt;
    std::erase_if(songs, std::not_fn(isSongOrSound));
    if (used.isThere) {
        std::set<std::string_view> gone;
        for (const std::string_view part : parts) {
            if (isDeleted(disk, used.home.at(part)))
                gone.insert(part);
            else if (disk.look(used.home.at(part)) != Found::folder)
                return std::nullopt;
        }
        std::erase_if(songs, [&](const FileInFolder& song) { return !gone.contains(partOf(song)); });
        return songs;
    }
    if (isOnRemovableDrive && isOnRemovableDrive(used.home.folder))
        return std::nullopt;
    // Another home folder can be in its place, or the same one without its note.
    const auto isAway = [&](const FileInFolder& song) { return isFileDeleted(disk, used.home.at(song.name)); };
    const bool isAllGone = isDeleted(disk, used.home.folder) ||
                           (disk.look(used.home.folder) == Found::folder && std::ranges::all_of(songs, isAway));
    return isAllGone ? std::optional(songs) : std::nullopt;
}

/// False when it did not work for all of them. The next call goes on.
bool SpareCopies::putAside(const UsedFolder& used, const Songs& songs)
{
    const HomeOfSongs copies = copiesOf(used.mark);
    for (const FileInFolder& song : songs) {
        DiskResult result = DiskResult::taken; // Such as from an earlier time that this folder was gone.
        for (int number = 1; result == DiskResult::taken && number <= mostTimesLost; ++number) {
            const HomeOfSongs aside{folder / lostFolder / (used.mark + "-" + std::to_string(number)), true};
            result = describe(aside, used);
            if (result == DiskResult::done)
                result = disk.makeFolder(aside.at(folderOfName(song.name)));
            if (result == DiskResult::done)
                result = disk.rename(copies.at(song.name), aside.at(song.name));
        }
        if (result != DiskResult::done && result != DiskResult::missing) // An earlier call has moved those already.
            return false;
    }
    return true;
}

/// taken when that place has songs from another folder.
DiskResult SpareCopies::describe(const HomeOfSongs& aside, const UsedFolder& used)
{
    NoteLine line;
    line.add("home", textOf(used.home.folder));
    if (used.home.isOnlyOurs)
        line.add("onlyOurs", "yes");
    if (used.isThere)
        line.add("homeIsThere", "yes");
    const std::string text = line.finish();
    const fs::path where = aside.folder / whereName;
    std::string there;
    const DiskResult read = disk.read(where, longestNote, there);
    if (read == DiskResult::done)
        return there == text ? DiskResult::done : DiskResult::taken;
    if (disk.look(where) == Found::file)
        return read;
    const DiskResult noted = copyNote(copiesOf(used.mark), aside);
    return noted == DiskResult::done || noted == DiskResult::missing ? put(where, text, {}) : noted;
}

/// The one with the newest song comes first.
std::vector<LostSongs> SpareCopies::allLost()
{
    const HomeOfSongs place{folder / lostFolder, true};
    std::vector<std::string> names;
    static_cast<void>(disk.listFolders(place.folder, names));
    std::vector<std::pair<FileInFolder, LostSongs>> all;
    for (const std::string& name : names) {
        LostSongs lost{.home = {}, .isHomeThere = false, .copies = {place.at(name), true}};
        std::string text;
        static_cast<void>(disk.read(lost.copies.folder / whereName, longestNote, text));
        for (const auto& line : linesOfNote(text))
            for (const auto& [key, value] : line) {
                if (key == "home")
                    lost.home.folder = pathOf(value);
                lost.home.isOnlyOurs = lost.home.isOnlyOurs || key == "onlyOurs";
                lost.isHomeThere = lost.isHomeThere || key == "homeIsThere";
            }
        const Songs songs = songsIn(lost.copies);
        if (!songs.empty() && !lost.home.folder.empty())
            all.emplace_back(*std::ranges::min_element(songs, isNewer), std::move(lost));
    }
    std::ranges::sort(all, isNewer, &std::pair<FileInFolder, LostSongs>::first);
    std::vector<LostSongs> sorted;
    for (auto& [newest, lost] : all)
        sorted.push_back(std::move(lost));
    return sorted;
}

/// Such as from the Recycle Bin, or because somebody has moved the folder back.
void SpareCopies::removeThoseThatAreBack(const LostSongs& lost)
{
    for (const FileInFolder& song : songsIn(lost.copies)) {
        Checksum copy;
        Checksum original;
        if (disk.checksum(lost.home.at(song.name), original) == DiskResult::done &&
            disk.checksum(lost.copies.at(song.name), copy) == DiskResult::done && copy == original)
            static_cast<void>(disk.remove(lost.copies.at(song.name)));
    }
}

std::optional<SongsToBringBack> SpareCopies::nextToBringBack(const GoOn& goOn)
{
    const auto locked = lock();
    if (!locked)
        return std::nullopt;
    BringOver over(disk, home, user, goOn);
    for (LostSongs& lost : allLost()) {
        removeThoseThatAreBack(lost);
        const auto look = [&] { return over.lookAt(lost.copies, true, knownFor(lost)); };
        SongsElsewhere found = look();
        if (found.from.folder != lost.copies.folder)
            continue; // An earlier start has not finished with another folder. That one comes first.
        if (found.next == SongsElsewhere::Next::remember) {
            over.remember(lost.copies);
            found = look();
        }
        if (goOn && !goOn())
            return std::nullopt;
        const bool isAgreed = found.next == SongsElsewhere::Next::bring;
        if (isAgreed || found.next == SongsElsewhere::Next::ask) {
            Songs songs = songsIn(lost.copies);
            std::erase_if(songs, [&](const FileInFolder& song) {
                return std::ranges::find(found.files, song.name) == found.files.end();
            });
            std::ranges::sort(songs, isNewer);
            return SongsToBringBack{std::move(lost), std::move(songs), isAgreed};
        }
        if (!found.isSettled) // An older folder could still have a song that somebody has deleted in this one.
            return std::nullopt;
        static_cast<void>(remove(lost)); // All of them are here, or somebody has deleted them here.
    }
    return std::nullopt;
}

BroughtOver SpareCopies::bringBack(const LostSongs& lost, const GoOn& goOn)
{
    const BroughtOver end = BringOver(disk, home, user, goOn).bringAll(lost.copies, knownFor(lost));
    if (!end.isComplete || end.othersAreThere || end.from != lost.copies.folder)
        return end;
    const auto locked = lock();
    if (locked) // If they stay, the next start finds that all of them are here.
        static_cast<void>(remove(lost));
    return end;
}

bool SpareCopies::drop(const LostSongs& lost)
{
    const auto locked = lock();
    if (!locked)
        return false;
    // This also ends a list that an earlier start has begun, but not one of another folder.
    BringOver over(disk, home, user);
    if (over.lookAt(lost.copies, true).from.folder == lost.copies.folder && over.leaveThere(lost.copies).notNoted)
        return false;
    return remove(lost);
}

bool SpareCopies::removeFromLost(const Checksum& content)
{
    bool areGone = true;
    for (const LostSongs& lost : allLost())
        for (const FileInFolder& song : songsIn(lost.copies)) {
            Checksum there;
            if (disk.checksum(lost.copies.at(song.name), there) == DiskResult::done && there == content)
                areGone = isGone(disk.remove(lost.copies.at(song.name))) && areGone;
        }
    return areGone;
}

/// What says where they were goes last, so that the app still knows it if some of them stay.
bool SpareCopies::remove(const LostSongs& lost)
{
    std::set<std::string, std::greater<>> folders{""}; // Those inside come first.
    for (const FileInFolder& song : songsIn(lost.copies)) {
        static_cast<void>(disk.remove(lost.copies.at(song.name)));
        for (std::string name = folderOfName(song.name); !name.empty(); name = folderOfName(name))
            folders.insert(name);
    }
    if (!songsIn(lost.copies).empty())
        return false;
    static_cast<void>(disk.remove(noteIn(lost.copies.folder)));
    static_cast<void>(disk.remove(lost.copies.folder / whereName));
    for (const std::string& name : folders)
        static_cast<void>(disk.removeEmptyFolder(lost.copies.at(name)));
    return true;
}

// Home folders that are there

void SpareCopies::tidy()
{
    const auto locked = lock();
    if (!locked || !areLostOnesAside())
        return;
    const auto used = homes.newestFirst();
    std::set<std::string> marks;
    for (const UsedFolder& each : used)
        if (canBeFolder(each.mark) && marks.insert(each.mark).second)
            removeDeleted(each.mark, used);
    addMissing();
    removeOldest();
}

/// Somebody has deleted them in Explorer or Finder, or given them other names. Only what is certain counts.
void SpareCopies::removeDeleted(const std::string& mark, const std::vector<UsedFolder>& used)
{
    std::vector<HomeOfSongs> places; // More than one if somebody has made a copy of the folder.
    for (const UsedFolder& each : used)
        if (each.mark == mark) {
            if (!each.isThere)
                return;
            places.push_back(each.home);
        }
    for (const FileInFolder& song : songsIn(copiesOf(mark))) {
        const auto isAway = [&](const HomeOfSongs& place) {
            return disk.look(place.at(partOf(song))) == Found::folder && isFileDeleted(disk, place.at(song.name));
        };
        if (std::ranges::all_of(places, isAway))
            static_cast<void>(disk.remove(copiesOf(mark).at(song.name)));
    }
}

/// Songs that were brought here, or that somebody has put here by hand. No more than there is room for. When the app is
/// on a stick, the computer may belong to somebody else, so it gets only what is saved there.
void SpareCopies::addMissing()
{
    if (isOnRemovableDrive && isOnRemovableDrive(home.folder))
        return;
    const Songs songs = songsAtHome();
    if (songs.empty() || !homes.savedIn(home, home.at(songs.front().name)))
        return;
    const std::string mark = markOf(disk, home.folder);
    const HomeOfSongs copies = copiesOf(mark);
    if (!canBeFolder(mark) || copyNote(home, copies) != DiskResult::done)
        return;
    std::vector<Copy> wanted = allCopies();
    std::map<fs::path, Copy> there;
    for (const Copy& copy : wanted)
        there[copy.file] = copy;
    std::erase_if(wanted, [&](const Copy& copy) { return isIn(copies.folder, copy.file); });
    for (const FileInFolder& song : songs)
        if (const auto size = disk.sizeOf(home.at(song.name)).value_or(0); size <= mostBytes)
            wanted.push_back({.file = copies.at(song.name),
                              .changed = song.changed,
                              .size = size,
                              .isSong = isOfKind(songFile, song.name),
                              .nameAtHome = song.name});
    for (const Copy& copy : thoseWithRoom(std::move(wanted))) {
        const auto old = there.find(copy.file);
        const bool isTheSame = old != there.end() && copy.changed && old->second.changed == copy.changed &&
                               old->second.size == copy.size;
        if (!copy.nameAtHome.empty() && !isTheSame) // If it fails, the next start tries again.
            static_cast<void>(copySong(copy.nameAtHome, copy.changed, copies));
    }
}

std::vector<SpareCopies::Copy> SpareCopies::allCopies()
{
    std::vector<Copy> copies;
    for (const std::string_view part : {keptFolder, lostFolder}) {
        const HomeOfSongs all{folder / part, true};
        for (const FileInFolder& song : songsIn(all))
            copies.push_back({.file = all.at(song.name),
                              .changed = song.changed,
                              .size = disk.sizeOf(all.at(song.name)).value_or(0),
                              .isSong = isOfKind(songFile, song.name),
                              .isLost = part == lostFolder,
                              .nameAtHome = {}});
    }
    return copies;
}

/// First the songs and then the sounds, because a song has the sounds that it uses. Of each kind, those of home folders
/// that are gone come first, because there is no other copy of them. Then come the newest ones.
std::vector<SpareCopies::Copy> SpareCopies::thoseWithRoom(std::vector<Copy> copies) const
{
    std::ranges::sort(copies, std::greater{},
                      [](const Copy& copy) { return std::tuple(copy.isSong, copy.isLost, copy.changed); });
    std::uint64_t bytes = 0;
    const auto isTooMuch = [&](const Copy& copy) { return (bytes += copy.size) > mostBytes; };
    copies.erase(std::ranges::find_if(copies, isTooMuch), copies.end());
    return copies;
}

void SpareCopies::removeOldest()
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

bool SpareCopies::keep(const fs::path& song)
{
    const auto name = nameInHome(disk, home.folder, song);
    if (!name || !isSongOrSound({*name, {}}))
        return true;
    const auto locked = lock();
    if (!locked || !areLostOnesAside() || !homes.savedIn(home, song))
        return false;
    FolderNote note;
    if (readFolderNote(disk, home.folder, note) != DiskResult::done)
        return false;
    if (!canBeFolder(note.mark))
        return true;
    const HomeOfSongs copies = copiesOf(note.mark);
    if (copyNote(home, copies) != DiskResult::done || !copySong(*name, changedOf(home.at(*name)), copies))
        return false;
    removeOldest();
    return true;
}

bool SpareCopies::forget(const fs::path& song, const std::optional<Checksum>& content)
{
    const auto name = nameInHome(disk, home.folder, song);
    if (!name)
        return true;
    const auto locked = lock();
    FolderNote note;
    if (!locked || readFolderNote(disk, home.folder, note) != DiskResult::done)
        return false;
    if (content && !note.known.contains(*content) &&
        addToFolderNote(disk, home.folder, knownLine({}, {*content})) != DiskResult::done)
        return false;
    if ((content && !removeFromLost(*content)) || !areLostOnesAside())
        return false;
    // Somebody can have saved another one with this name since then.
    if (!canBeFolder(note.mark) || disk.look(home.at(*name)) == Found::file)
        return true;
    const HomeOfSongs copies = copiesOf(note.mark);
    const fs::path copy = copies.at(*name);
    finishPut(copy);
    if (!isGone(disk.remove(copy)) && !isFileDeleted(disk, copy)) // Windows calls it unreachable without its folder.
        return false;
    return isFileDeleted(disk, noteIn(copies.folder)) || copyNote(home, copies) == DiskResult::done;
}

} // namespace iconsequence
