#include "songfile/storage/BringOver.h"

#include "songfile/format/CleanText.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/FileLimits.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <string_view>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view unfinishedEnding = ".bringing";

/// After copying, the app looks whether all of them have come, because a song can change meanwhile. If that goes on,
/// the next start brings the rest.
constexpr int mostRounds = 3;

/// So many files can have the same name with a number.
constexpr int longestRow = 10'000;

std::string joined(const std::string& folder, const std::string& name)
{
    return folder.empty() ? name : folder + "/" + name;
}

bool isInside(const fs::path& path, const fs::path& folder)
{
    return std::mismatch(folder.begin(), folder.end(), path.begin(), path.end()).first == folder.end();
}

struct FoundFile {
    std::string name;
    std::optional<fs::file_time_type> changed;
    Checksum content;
};

/// The songs and sounds in a home folder.
struct FoundFiles {
    bool isThere = false;    ///< The home folder itself.
    bool wasStopped = false; ///< Then this says nothing about what is there.
    std::vector<FoundFile> files;
    std::vector<std::string> unfinished; ///< Files that were being written when the app stopped.
    std::vector<NotBrought> notReadable;

    std::set<Checksum> contents() const
    {
        std::set<Checksum> all;
        for (const FoundFile& file : files)
            all.insert(file.content);
        return all;
    }
};

/// Walks through the folders that can hold songs of ours, and reads the songs and sounds in them.
class Walk {
public:
    /// The other home folder can be inside this one, or the other way round. What is in there does not count here.
    Walk(Disk& usedDisk, const GoOn& usedGoOn, HomeOfSongs itsHome, const HomeOfSongs& otherHome)
        : disk(usedDisk), goOn(usedGoOn), home(std::move(itsHome)), own(disk.resolved(home.folder)),
          other(disk.resolved(otherHome.folder))
    {
    }

    FoundFiles walk(const std::set<std::string>& otherFolders)
    {
        found.isThere = disk.look(home.folder) == Found::folder;
        if (!found.isThere)
            return std::move(found);
        if (home.isOnlyOurs)
            look("", Depth::allButExports);
        look(std::string(songsInHome), Depth::all);
        look(std::string(soundsInHome), Depth::all);
        for (const std::string& folder : otherFolders)
            look(folder, Depth::onlyThis);
        std::ranges::sort(found.files, {}, &FoundFile::name);
        return std::move(found);
    }

private:
    enum class Depth { onlyThis, all, allButExports };

    bool isOfTheOther(const fs::path& real) const
    {
        return isInside(real, other) && !(isInside(own, other) && isInside(real, own));
    }

    void look(const std::string& name, Depth depth)
    {
        const fs::path real = disk.resolved(home.at(name));
        // A link can lead back to a folder around it, and to one that was looked at already.
        const bool leadsBack = !name.empty() && isInside(disk.resolved(home.at(folderOfName(name))), real);
        if (leadsBack || isOfTheOther(real) || !lookedAt.insert(real).second)
            return;
        lookAtFiles(name, depth);
        if (depth != Depth::onlyThis)
            lookAtFolders(name, depth);
    }

    void lookAtFiles(const std::string& folder, Depth depth)
    {
        std::vector<FileInFolder> files;
        if (const DiskResult listed = disk.list(home.at(folder), files); listed != DiskResult::done)
            return cannotList(folder, depth, listed);
        for (const FileInFolder& file : files) {
            const std::string name = joined(folder, file.name);
            if (isNamedLike(songFile, file.name) || isNamedLike(soundFile, file.name))
                read(name, file.changed);
            else if (file.name.ends_with(unfinishedEnding))
                found.unfinished.push_back(name);
        }
    }

    void lookAtFolders(const std::string& folder, Depth depth)
    {
        std::vector<std::string> names;
        if (const DiskResult listed = disk.listFolders(home.at(folder), names); listed != DiskResult::done)
            return cannotList(folder, depth, listed);
        for (const std::string& name : names)
            if (depth != Depth::allButExports || withSmallLetters(name) != withSmallLetters(exportsInHome))
                look(joined(folder, name), Depth::all);
    }

    void cannotList(const std::string& folder, Depth depth, DiskResult why)
    {
        const Found there = disk.look(home.at(folder));
        // Nobody has made it yet, or somebody has deleted a folder in which a song was saved once.
        if (there == Found::nothing || (there == Found::unreachable && depth == Depth::onlyThis))
            return;
        found.notReadable.push_back({home.at(folder), why});
    }

    void read(const std::string& name, std::optional<fs::file_time_type> changed)
    {
        found.wasStopped = found.wasStopped || (goOn && !goOn());
        if (found.wasStopped)
            return;
        std::string contents;
        const DiskResult result = disk.read(home.at(name), largestFile, contents);
        if (result == DiskResult::done)
            found.files.push_back({name, changed, checksumOf(contents)});
        // One that is too big belongs to another program with the same ending.
        else if (result != DiskResult::missing && result != DiskResult::tooBig)
            found.notReadable.push_back({home.at(name), result});
    }

    Disk& disk;
    const GoOn& goOn;
    const HomeOfSongs home;
    const fs::path own;
    const fs::path other;
    std::set<fs::path> lookedAt;
    FoundFiles found;
};

/// What the note of a home folder says about songs from another one.
std::set<Checksum> knownFrom(Disk& disk, const FolderNote& note, const fs::path& from)
{
    std::set<Checksum> known = note.known;
    for (const auto& [home, contents] : note.knownThrough)
        if (!disk.isSameFile(home, from).value_or(false))
            known.insert(contents.begin(), contents.end());
    return known;
}

/// Short names, links and other drive letters write the same folder in another way. Nothing when nobody can tell.
std::optional<bool> areTheSame(Disk& disk, const fs::path& one, const fs::path& other)
{
    if (const auto same = disk.isSameFile(one, other))
        return same;
    if (disk.resolved(one) == disk.resolved(other))
        return true;
    // One that is not there is not the other one.
    const bool areBothThere = disk.look(one) == Found::folder && disk.look(other) == Found::folder;
    return areBothThere ? std::nullopt : std::optional(false);
}

/// Two home folders, and what is known about them.
struct Homes {
    Homes(Disk& usedDisk, const GoOn& usedGoOn, HomeOfSongs target)
        : disk(usedDisk), goOn(usedGoOn), to(std::move(target))
    {
    }

    /// Afterwards, from is the folder where an earlier start has not finished, if there is one.
    DiskResult readNotes(const HomeOfSongs& wanted)
    {
        from = wanted;
        const DiskResult result = readFolderNote(disk, to.folder, note);
        if (note.unfinished)
            from = note.unfinished->from;
        noteThereIsReadable = readFolderNote(disk, from.folder, noteThere) == DiskResult::done;
        areSame = areTheSame(disk, from.folder, to.folder);
        // Another stick can have the same letter now.
        isAnother = note.unfinished && note.unfinished->mark != noteThere.mark && !note.unfinished->mark.empty();
        return result;
    }

    /// If an earlier start has not finished, the old folder is gone, and this one is in its place now.
    bool hasNothingToBring() const { return !note.unfinished && areSame.value_or(false); }

    void lookHere()
    {
        std::set<std::string> folders = note.otherFolders;
        if (note.unfinished) // Files can be there that came right before the app was stopped.
            for (const std::string& file : note.unfinished->files)
                folders.insert(folderOfName(file));
        here = Walk(disk, goOn, to, from).walk(folders);
        known = knownFrom(disk, note, from.folder);
        known.merge(here.contents());
    }

    FoundFiles lookThere() const
    {
        if (isAnother || areSame.value_or(false))
            return {};
        FoundFiles there = Walk(disk, goOn, from, to).walk(noteThere.otherFolders);
        // It says in which other folders songs are.
        if (there.isThere && !noteThereIsReadable)
            there.notReadable.push_back({noteIn(from.folder), DiskResult::failed});
        return there;
    }

    /// Two files with the same content both come if they were found together.
    bool isMissing(const FoundFile& file) const
    {
        return !known.contains(file.content) || (note.unfinished && note.unfinished->files.contains(file.name));
    }

    std::vector<FoundFile> missingOf(const FoundFiles& there) const
    {
        std::vector<FoundFile> missing;
        for (const FoundFile& file : there.files)
            if (isMissing(file))
                missing.push_back(file);
        return missing;
    }

    Disk& disk;
    const GoOn& goOn;
    const HomeOfSongs to;
    HomeOfSongs from;
    FolderNote note;
    FolderNote noteThere;
    bool noteThereIsReadable = false;
    std::optional<bool> areSame; ///< Without an answer nothing is copied, because it could go beside itself.
    bool isAnother = false; ///< The folder there is not the one from which an earlier start has begun.
    FoundFiles here;
    std::set<Checksum> known; ///< What must not come again.
};

std::vector<std::string> namesOf(const std::vector<FoundFile>& files)
{
    std::vector<std::string> names;
    std::ranges::transform(files, std::back_inserter(names), &FoundFile::name);
    return names;
}

/// The name itself comes first, and then "Bus 2", "Bus 3" and so on. "Bus 2" goes on with "Bus 3", but "Tour 2024" with
/// "Tour 2024 2".
std::string nameInRow(const std::string& name, int place)
{
    if (place == 1)
        return name;
    const std::size_t ending = name.rfind('.');
    std::string start = name.substr(0, ending);
    int number = place;
    const std::size_t space = start.rfind(' ');
    const std::string last = space == std::string::npos ? "" : start.substr(space + 1);
    if (!last.empty() && last.size() < 3 && last.find_first_not_of("0123456789") == std::string::npos) {
        number = std::stoi(last) + place - 1;
        start.resize(space);
    }
    return start + " " + std::to_string(number) + name.substr(ending);
}

/// The beginning of the name that a file has while it is written.
std::string unfinishedStart(const std::string& name)
{
    const std::string folder = folderOfName(name);
    const std::string file = name.substr(folder.empty() ? 0 : folder.size() + 1);
    // As for a save, so that it is not too long for the drive.
    return joined(folder, std::string(firstCharacters(file.substr(0, file.rfind('.')), 50)) + " ");
}

/// Copies what is missing. Only one copy of the app does this at a time.
class Copying {
public:
    Copying(Homes& usedHomes, BroughtOver& itsEnd) : disk(usedHomes.disk), homes(usedHomes), end(itsEnd) {}

    void copyAll()
    {
        for (int round = 0; round < mostRounds; ++round) {
            const FoundFiles there = homes.lookThere();
            if (there.wasStopped)
                return;
            if (!there.isThere)
                return allAreMissing();
            const std::vector<FoundFile> files = homes.missingOf(there);
            end.missing = there.notReadable;
            if (files.empty())
                return finish(there);
            if (!noteWhatIsToCome(files))
                return;
            copy(files);
            if (wasStopped || !end.missing.empty())
                return;
        }
    }

private:
    void allAreMissing()
    {
        if (homes.note.unfinished && homes.note.unfinished->files.empty()) {
            end.isComplete = true;
            return static_cast<void>(addToFolderNote(disk, homes.to.folder, finishedLine(homes.from.folder, {})));
        }
        end.stoppedBy = DiskResult::unreachable;
        if (homes.note.unfinished)
            for (const std::string& name : homes.note.unfinished->files)
                end.missing.push_back({homes.from.at(name), DiskResult::unreachable});
    }

    /// This comes before anything else, because the next start must go on although there is a Songs folder by then.
    bool noteWhatIsToCome(const std::vector<FoundFile>& files)
    {
        const std::vector<std::string> names = namesOf(files);
        auto& unfinished = homes.note.unfinished;
        if (unfinished && std::ranges::includes(unfinished->files, names))
            return true;
        DiskResult result = disk.makeFolder(homes.to.folder);
        if (result == DiskResult::done && !disk.canRenameSafely(homes.to.folder))
            result = DiskResult::failed;
        if (result == DiskResult::done)
            result = addToFolderNote(disk, homes.to.folder, toBringLine(homes.from, homes.noteThere.mark, names));
        if (result != DiskResult::done) {
            end.stoppedBy = result;
            for (const std::string& name : names)
                end.missing.push_back({homes.from.at(name), result});
            return false;
        }
        if (!unfinished)
            unfinished = FolderNote::Unfinished{homes.from, homes.noteThere.mark, {}, {}};
        unfinished->files = {names.begin(), names.end()};
        return true;
    }

    /// Those that can keep their names come first. Otherwise a second "Bus" could take the name of a real "Bus 2".
    void copy(const std::vector<FoundFile>& files)
    {
        std::vector<FoundFile> withTakenNames;
        for (const FoundFile& file : files)
            if (copy(file, 1) == DiskResult::taken)
                withTakenNames.push_back(file);
        for (const FoundFile& file : withTakenNames)
            if (copy(file, longestRow) == DiskResult::taken)
                end.missing.push_back({homes.from.at(file.name), DiskResult::taken});
    }

    /// taken when all names up to this place in the row belong to other files. Everything else is told in end.
    DiskResult copy(const FoundFile& file, int lastPlace)
    {
        wasStopped = wasStopped || (homes.goOn && !homes.goOn());
        if (wasStopped)
            return DiskResult::done;
        DiskResult result = end.stoppedBy.value_or(DiskResult::done);
        std::string contents;
        if (result == DiskResult::done)
            result = disk.read(homes.from.at(file.name), largestFile, contents);
        if (result == DiskResult::missing) // Somebody has deleted or renamed it just now. The next look tells.
            return result;
        if (result == DiskResult::done)
            result = bring(file, contents, lastPlace);
        if (result == DiskResult::done || result == DiskResult::taken)
            return result;
        end.missing.push_back({homes.from.at(file.name), result});
        if (result == DiskResult::full || result == DiskResult::unreachable)
            end.stoppedBy = result;
        return result;
    }

    DiskResult bring(const FoundFile& file, const std::string& contents, int lastPlace)
    {
        if (const DiskResult made = disk.makeFolder(homes.to.at(folderOfName(file.name))); made != DiskResult::done)
            return made;
        removeUnfinished(file.name, contents);
        for (int place = 1; place <= lastPlace; ++place) {
            const std::string name = nameInRow(file.name, place);
            const DiskResult result = putAt(file, contents, homes.to.at(name));
            if (result == DiskResult::done)
                noteBrought({file.name, name}, checksumOf(contents));
            if (result != DiskResult::taken)
                return result;
        }
        return DiskResult::taken;
    }

    /// done when the file has this name now, or had it already.
    DiskResult putAt(const FoundFile& file, const std::string& contents, const fs::path& target)
    {
        Found found = disk.look(target);
        if (found == Found::nothing) {
            if (const DiskResult written = write(file, contents, target); written != DiskResult::taken)
                return written;
            found = disk.look(target);
        }
        if (found == Found::folder)
            return DiskResult::taken;
        // When it cannot be read, nobody knows whether it is the same. Then a later start brings it.
        Checksum there;
        if (const DiskResult read = disk.checksum(target, there); read != DiskResult::done)
            return read;
        return there == checksumOf(contents) ? DiskResult::done : DiskResult::taken;
    }

    DiskResult write(const FoundFile& file, const std::string& contents, const fs::path& target)
    {
        const fs::path unfinished =
            homes.to.at(unfinishedStart(file.name) + randomLetters() + std::string(unfinishedEnding));
        if (const DiskResult written = writeNewFile(disk, unfinished, contents); written != DiskResult::done)
            return written;
        if (file.changed) // A song with a new date is still better than none.
            static_cast<void>(disk.setChanged(unfinished, *file.changed));
        const DiskResult named = disk.rename(unfinished, target);
        if (named != DiskResult::done)
            static_cast<void>(disk.removeOurs(unfinished, checksumOf(contents)));
        return named;
    }

    /// The app was stopped while it wrote this file. What it left is the beginning of the original, so nothing is lost
    /// with it, whoever made it.
    void removeUnfinished(const std::string& name, const std::string& contents)
    {
        const std::string start = withSmallLetters(unfinishedStart(name));
        for (const std::string& each : homes.here.unfinished) {
            std::string part;
            if (withSmallLetters(each).starts_with(start) &&
                disk.read(homes.to.at(each), largestFile, part) == DiskResult::done && contents.starts_with(part))
                static_cast<void>(disk.removeOurs(homes.to.at(each), checksumOf(part)));
        }
    }

    void noteBrought(const NewName& name, const Checksum& content)
    {
        // If this fails, the next start finds the file by its name and content.
        static_cast<void>(addToFolderNote(disk, homes.to.folder, broughtLine(name, content)));
        homes.note.unfinished->files.erase(name.wanted);
        homes.known.insert(content);
        ++end.files;
        if (name.got != name.wanted)
            end.newNames.push_back(name);
    }

    void finish(const FoundFiles& there)
    {
        end.isComplete = there.notReadable.empty();
        const std::set<Checksum> contents = there.contents();
        const bool isNoted = !homes.note.unfinished && std::ranges::includes(homes.note.known, contents);
        if (!end.isComplete || isNoted)
            return;
        std::set<Checksum> knownThere = homes.noteThere.known;
        for (const auto& [home, known] : homes.noteThere.knownThrough)
            knownThere.insert(known.begin(), known.end());
        std::string lines = finishedLine(homes.from.folder, contents);
        if (!knownThere.empty())
            lines = knownThroughLine(homes.from.folder, knownThere) + lines;
        // If this fails, the next start looks once more and finds that everything is here.
        static_cast<void>(addToFolderNote(disk, homes.to.folder, lines));
    }

    Disk& disk;
    Homes& homes;
    BroughtOver& end;
    bool wasStopped = false;
};

} // namespace

BringOver::BringOver(Disk& usedDisk, HomeOfSongs target, fs::path itsLockFile, GoOn usedGoOn)
    : disk(usedDisk), to(std::move(target)), lockFile(std::move(itsLockFile)), goOn(std::move(usedGoOn))
{
}

SongsElsewhere BringOver::lookAt(const HomeOfSongs& from, bool isOnRemovableDrive)
{
    using Next = SongsElsewhere::Next;
    Homes homes(disk, goOn, to);
    const DiskResult read = homes.readNotes(from);
    SongsElsewhere found{.next = Next::nothing, .from = homes.from, .files = {}, .notReadable = {}};
    if (read != DiskResult::done)
        found.notReadable.push_back({noteIn(to.folder), read});
    if (read != DiskResult::done || homes.hasNothingToBring())
        return found;
    if (!homes.areSame) {
        found.notReadable.push_back({homes.from.folder, DiskResult::failed});
        return found;
    }
    homes.lookHere();
    const FoundFiles there = homes.lookThere();
    if (homes.here.wasStopped || there.wasStopped)
        return found;
    found.files = namesOf(homes.missingOf(there));
    found.notReadable = there.notReadable;
    const bool isNewCopy = !homes.here.isThere || disk.look(to.at(songsInHome)) == Found::nothing;
    if (homes.note.unfinished || (!found.files.empty() && isNewCopy && !isOnRemovableDrive))
        found.next = Next::bring;
    else if (!found.files.empty())
        found.next = Next::ask;
    return found;
}

BroughtOver BringOver::bring(const HomeOfSongs& from)
{
    BroughtOver end;
    end.from = from.folder;
    static_cast<void>(disk.makeFolder(lockFile.parent_path())); // If that fails, the lock says why.
    std::unique_ptr<FolderLock> lock;
    const DiskResult locked = disk.lock(lockFile, lock);
    end.anotherIsAtIt = locked == DiskResult::inUse;
    Homes homes(disk, goOn, to);
    const DiskResult ready = locked == DiskResult::done ? homes.readNotes(from) : locked;
    if (ready != DiskResult::done) {
        end.stoppedBy = ready;
        return end;
    }
    end.from = homes.from.folder;
    if (homes.note.unfinished)
        end.newNames = homes.note.unfinished->newNames;
    end.isComplete = homes.hasNothingToBring();
    if (end.isComplete)
        return end;
    if (!homes.areSame) {
        end.stoppedBy = DiskResult::failed;
        end.missing.push_back({homes.from.folder, DiskResult::failed});
        return end;
    }
    homes.lookHere();
    if (!homes.here.wasStopped)
        Copying(homes, end).copyAll();
    return end;
}

std::vector<fs::path> BringOver::leaveThere(const HomeOfSongs& from)
{
    Homes homes(disk, goOn, to);
    if (homes.readNotes(from) != DiskResult::done || homes.hasNothingToBring() || !homes.areSame)
        return {};
    homes.lookHere();
    const FoundFiles there = homes.lookThere();
    if (homes.here.wasStopped || there.wasStopped)
        return {};
    std::set<fs::path> left;
    for (const FoundFile& file : homes.missingOf(there))
        left.insert(homes.from.at(file.name));
    if (homes.note.unfinished)
        for (const std::string& name : homes.note.unfinished->files)
            left.insert(homes.from.at(name));
    // If this fails, the app asks again.
    static_cast<void>(addToFolderNote(disk, to.folder, finishedLine(homes.from.folder, there.contents())));
    return {left.begin(), left.end()};
}

} // namespace iconsequence
