#include "songfile/storage/BringOver.h"

#include "songfile/format/CleanText.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/FileLimits.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <map>
#include <memory>
#include <set>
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

/// A file or a folder. An empty name is the home folder itself.
struct NotReadable {
    std::string name;
    DiskResult why;
    std::optional<std::uint64_t> size; ///< Nothing for a folder.
};

/// The songs and sounds in a home folder.
struct FoundFiles {
    bool isThere = false;    ///< The home folder itself.
    bool wasStopped = false; ///< Then this says nothing about what is there.
    std::vector<FoundFile> files;
    std::vector<std::string> unfinished; ///< Files that were being written when the app stopped.
    std::vector<NotReadable> notReadable;

    std::set<Checksum> contents() const
    {
        std::set<Checksum> all;
        for (const FoundFile& file : files)
            all.insert(file.content);
        return all;
    }
};

bool isOurs(std::string_view fileName)
{
    return isNamedLike(songFile, fileName) || isNamedLike(soundFile, fileName);
}

/// Up to macOS 13, "Bus.rib" is called ".Bus.rib.icloud" while it is only in iCloud. Empty for every other name.
std::string nameInCloud(std::string_view fileName)
{
    constexpr std::string_view ending = ".icloud";
    if (!fileName.starts_with('.') || !fileName.ends_with(ending) || fileName.size() <= ending.size())
        return {};
    return std::string(fileName.substr(1, fileName.size() - ending.size() - 1));
}

/// False for a folder that nobody can reach, because its drive is out or for lack of rights. It may still be there.
bool isDeleted(Disk& disk, fs::path folder)
{
    Found found = disk.look(folder);
    while (found == Found::unreachable && folder.has_relative_path()) {
        folder = folder.parent_path();
        found = disk.look(folder);
    }
    return found == Found::nothing || (found == Found::file && !disk.isLink(folder));
}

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
        // It can have gone meanwhile. Then what was found is not all.
        found.isThere = disk.look(home.folder) == Found::folder;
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
        lookAtFiles(name);
        if (depth != Depth::onlyThis)
            lookAtFolders(name, depth);
    }

    void lookAtFiles(const std::string& folder)
    {
        std::vector<FileInFolder> files;
        if (const DiskResult listed = disk.list(home.at(folder), files); listed != DiskResult::done)
            return cannotList(folder, listed);
        for (const FileInFolder& file : files) {
            const std::string name = joined(folder, file.name);
            if (isOurs(file.name))
                read(name, file.changed);
            else if (const std::string itsName = nameInCloud(file.name); isOurs(itsName))
                found.notReadable.push_back({joined(folder, itsName), DiskResult::failed, {}});
            else if (file.name.ends_with(unfinishedEnding))
                found.unfinished.push_back(name);
        }
    }

    void lookAtFolders(const std::string& folder, Depth depth)
    {
        std::vector<std::string> names;
        std::vector<std::string> links; // Each of them may lead to a folder with songs.
        DiskResult listed = disk.listFolders(home.at(folder), names);
        if (listed == DiskResult::done)
            listed = disk.listLinksToMissingDrives(home.at(folder), links);
        if (listed != DiskResult::done)
            return cannotList(folder, listed);
        names.insert(names.end(), links.begin(), links.end());
        for (const std::string& name : names)
            if (depth != Depth::allButExports || withSmallLetters(name) != withSmallLetters(exportsInHome))
                look(joined(folder, name), Depth::all);
    }

    void cannotList(const std::string& folder, DiskResult why)
    {
        // Often nobody has made it yet, or somebody has deleted a folder in which a song was saved once.
        if (!isDeleted(disk, home.at(folder)))
            found.notReadable.push_back({folder, why, {}});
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
            found.notReadable.push_back({name, result, disk.sizeOf(home.at(name))});
    }

    Disk& disk;
    const GoOn& goOn;
    const HomeOfSongs home;
    const fs::path own;
    const fs::path other;
    std::set<fs::path> lookedAt;
    FoundFiles found;
};

/// What other releases knew than the one in this folder. If somebody goes back to an old state in that one, it counts.
std::set<Checksum> knownThroughOthers(Disk& disk, const FolderNote& note, const fs::path& from,
                                      const std::string& itsMark)
{
    std::set<Checksum> known;
    for (const auto& [home, mark, contents] : note.knownThrough) {
        const bool haveMarks = !mark.empty() && !itsMark.empty();
        if (!(haveMarks ? mark == itsMark : disk.isSameFile(home, from).value_or(false)))
            known.insert(contents.begin(), contents.end());
    }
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

/// What is in the other home folder and not in this one.
struct Missing {
    std::vector<FoundFile> files;
    std::map<std::string, NotBrought> notReadable; ///< Nobody can say whether these are missing.

    bool isEmpty() const { return files.empty() && notReadable.empty(); }
    std::vector<NotBrought> whyNotReadable() const
    {
        std::vector<NotBrought> all;
        for (const auto& [name, each] : notReadable)
            all.push_back(each);
        return all;
    }
};

/// Two home folders, and what is known about them.
struct Homes {
    Homes(Disk& usedDisk, const GoOn& usedGoOn, HomeOfSongs target)
        : disk(usedDisk), goOn(usedGoOn), to(std::move(target))
    {
    }

    /// Afterwards, from is the folder where an earlier start has not finished, if there is one.
    DiskResult readNotes(const HomeOfSongs& wanted)
    {
        const DiskResult result = readFolderNote(disk, to.folder, note);
        from = note.unfinished ? whereItIsNow(*note.unfinished, wanted) : wanted;
        noteThereIsReadable = readFolderNote(disk, from.folder, noteThere) == DiskResult::done;
        areSame = areTheSame(disk, from.folder, to.folder);
        return result;
    }

    /// If an earlier start has not finished, the old folder is gone, and this one is in its place now.
    bool hasNothingToBring() const { return !note.unfinished && areSame.value_or(false); }

    void lookHere()
    {
        std::set<std::string> folders = note.otherFolders;
        if (note.unfinished) // Files can be there that came right before the app was stopped.
            for (const auto& [name, content] : note.unfinished->files)
                folders.insert(folderOfName(name));
        here = Walk(disk, goOn, to, from).walk(folders);
        known = here.contents();
        known.insert(note.known.begin(), note.known.end());
        knownThrough = knownThroughOthers(disk, note, from.folder, noteThere.mark);
    }

    FoundFiles lookThere()
    {
        if (isAnother.value_or(false) || areSame.value_or(false))
            return {};
        FoundFiles there = Walk(disk, goOn, from, to).walk(noteThere.otherFolders);
        if (there.wasStopped || !there.isThere)
            return there;
        if (!isAnother)
            isAnother = note.unfinished && !isTheSameAsBefore(*note.unfinished, there);
        if (*isAnother)
            return {};
        if (!noteThereIsReadable) // It says in which other folders songs are.
            there.notReadable.push_back({"", DiskResult::failed, {}});
        return there;
    }

    Missing missingOf(const FoundFiles& there) const
    {
        Missing missing;
        for (const auto& [name, why, size] : there.notReadable)
            missing.notReadable[name] = {from.at(name), why, {}};
        for (const FoundFile& file : there.files) {
            const bool wasListed = isListed(file); // Two equal files both come if they were found together.
            if (!wasListed && (known.contains(file.content) || knownThrough.contains(file.content)))
                continue;
            const NotReadable* perhaps = wasListed ? nullptr : whatCouldBe(file);
            if (perhaps)
                missing.notReadable[file.name] = {from.at(file.name), perhaps->why, to.at(perhaps->name)};
            else
                missing.files.push_back(file);
        }
        return missing;
    }

    /// Of an earlier start, when that folder is not there.
    std::vector<NotBrought> listed() const
    {
        std::set<std::string> names;
        if (note.unfinished) {
            names = note.unfinished->notReadable;
            for (const auto& [name, content] : note.unfinished->files)
                names.insert(name);
        }
        std::vector<NotBrought> all;
        for (const std::string& name : names)
            all.push_back({from.at(name), DiskResult::unreachable, {}});
        return all;
    }

    /// The songs there that must not come again. Not those that only another release has given up, because they may
    /// still come from that one.
    std::set<Checksum> toNote(const FoundFiles& there) const
    {
        std::set<Checksum> contents = there.contents();
        std::erase_if(contents,
                      [&](const Checksum& each) { return knownThrough.contains(each) && !known.contains(each); });
        return contents;
    }

    /// Whether the note here does not say all of that yet.
    bool hasNews(const FoundFiles& there) const
    {
        return !std::ranges::includes(note.known, toNote(there)) || !whatIsKnownThere().empty();
    }

    /// What that folder knew about songs from others, as a line for the note here. Empty when that has it already.
    std::string whatIsKnownThere() const
    {
        FolderNote::KnownThrough all{from.folder, noteThere.mark, noteThere.known};
        for (const auto& through : noteThere.knownThrough)
            all.contents.insert(through.contents.begin(), through.contents.end());
        const auto hasAll = [&](const FolderNote::KnownThrough& each) {
            return each.home == all.home && each.mark == all.mark && std::ranges::includes(each.contents, all.contents);
        };
        const bool isNoted = all.contents.empty() || std::ranges::any_of(note.knownThrough, hasAll);
        return isNoted ? std::string() : knownThroughLine(all);
    }

    Disk& disk;
    const GoOn& goOn;
    const HomeOfSongs to;
    HomeOfSongs from;
    FolderNote note;
    FolderNote noteThere;
    bool noteThereIsReadable = false;
    std::optional<bool> areSame; ///< Without an answer nothing is copied, because it could go beside itself.
    FoundFiles here;
    std::set<Checksum> known;        ///< What has been here.
    std::set<Checksum> knownThrough; ///< What another release has had. This and known must not come again.

private:
    /// The folder of an earlier start can have been moved, or its stick has another letter. Then it is the wanted one
    /// if that has its mark.
    HomeOfSongs whereItIsNow(const FolderNote::Unfinished& begun, const HomeOfSongs& wanted) const
    {
        const bool isMoved = !begun.mark.empty() && begun.mark != note.mark &&
                             markOf(disk, begun.from.folder) != begun.mark && markOf(disk, wanted.folder) == begun.mark;
        return isMoved ? HomeOfSongs{wanted.folder, begun.from.isOnlyOurs || wanted.isOnlyOurs} : begun.from;
    }

    /// Another stick can have the same letter now. Without two marks to compare, the folder is the same one if it has
    /// a song that was on the list.
    bool isTheSameAsBefore(const FolderNote::Unfinished& begun, const FoundFiles& there) const
    {
        if (!begun.mark.empty() && !noteThere.mark.empty())
            return begun.mark == noteThere.mark;
        const auto wasListed = [&](const FoundFile& file) { return begun.contents.contains(file.content); };
        return std::ranges::any_of(there.files, wasListed);
    }

    bool isListed(const FoundFile& file) const
    {
        if (!note.unfinished)
            return false;
        const auto listed = note.unfinished->files.find(file.name);
        return (listed != note.unfinished->files.end() && listed->second == file.content) || isTwinOfListed(file);
    }

    /// It has the same content as one on the list, but could not be read when that was found.
    bool isTwinOfListed(const FoundFile& file) const
    {
        const FolderNote::Unfinished& list = *note.unfinished;
        const auto hasCome = [&](const NewName& each) { return each.wanted == file.name; };
        if (!list.contents.contains(file.content) || std::ranges::any_of(list.names, hasCome))
            return false;
        for (std::string name = file.name; !name.empty(); name = folderOfName(name))
            if (list.notReadable.contains(name))
                return true;
        return false;
    }

    /// Something here that nobody can read, and that this song could be in already.
    const NotReadable* whatCouldBe(const FoundFile& file) const
    {
        const auto fits = [&](const NotReadable& each) { return !each.size || *each.size == file.content.size; };
        const auto found = std::ranges::find_if(here.notReadable, fits);
        return found == here.notReadable.end() ? nullptr : &*found;
    }

    std::optional<bool> isAnother; ///< The folder there is not the one from which an earlier start has begun.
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
        for (int round = 1;; ++round) {
            const FoundFiles there = homes.lookThere();
            if (there.wasStopped)
                return;
            if (!there.isThere)
                return allAreMissing();
            const Missing missing = homes.missingOf(there);
            if (missing.isEmpty())
                return finish(there);
            end.missing = missing.whyNotReadable();
            // When nothing can come, there is nothing to go on with, and the next start looks again anyway.
            if ((missing.files.empty() && !homes.note.unfinished) || !noteWhatIsToCome(missing))
                return;
            if (round > mostRounds) // They change all the time.
                return tellAll(missing.files, DiskResult::inUse);
            copy(missing.files);
            if (wasStopped || !end.missing.empty())
                return;
        }
    }

private:
    void allAreMissing()
    {
        if (homes.note.unfinished && homes.listed().empty()) {
            end.isComplete = true;
            return addToNote(finishedLine(homes.from.folder, {}));
        }
        end.stoppedBy = DiskResult::unreachable;
        end.missing = homes.listed();
        if (end.missing.empty())
            end.missing.push_back({homes.from.folder, DiskResult::unreachable, {}});
    }

    void tellAll(const std::vector<FoundFile>& files, DiskResult why)
    {
        for (const FoundFile& file : files)
            end.missing.push_back({homes.from.at(file.name), why, {}});
    }

    /// This comes before anything else, because the next start must go on although there is a Songs folder by then.
    bool noteWhatIsToCome(const Missing& missing)
    {
        FolderNote::Unfinished next;
        next.from = homes.from;
        next.mark = homes.noteThere.mark;
        for (const FoundFile& file : missing.files) {
            next.files[file.name] = file.content;
            next.contents.insert(file.content);
        }
        for (const auto& [name, why] : missing.notReadable)
            next.notReadable.insert(name);

        DiskResult result = disk.makeFolder(homes.to.folder);
        if (result == DiskResult::done && !disk.canRenameSafely(homes.to.folder))
            result = DiskResult::failed;
        if (result == DiskResult::done && !isNoted(next))
            result = addToFolderNote(disk, homes.to.folder, toBringLine(next));
        if (result != DiskResult::done) {
            end.stoppedBy = result;
            tellAll(missing.files, result);
            return false;
        }
        if (auto& last = homes.note.unfinished) {
            next.contents.merge(last->contents);
            next.names = std::move(last->names);
        }
        homes.note.unfinished = std::move(next);
        return true;
    }

    bool isNoted(const FolderNote::Unfinished& list) const
    {
        const auto& last = homes.note.unfinished;
        return last && last->from.folder == list.from.folder && last->mark == list.mark && last->files == list.files &&
               last->notReadable == list.notReadable;
    }

    /// If this fails, the lines come along with the next ones. If nothing more comes, the next start finds that all
    /// files are here, and notes them again.
    void addToNote(const std::string& lines)
    {
        notWritten += lines;
        if (addToFolderNote(disk, homes.to.folder, notWritten) == DiskResult::done)
            notWritten.clear();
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
                tellAll({file}, DiskResult::taken);
    }

    /// taken when all names up to this place in the row belong to other files. Everything else is told in end.
    DiskResult copy(FoundFile file, int lastPlace)
    {
        wasStopped = wasStopped || (homes.goOn && !homes.goOn());
        if (wasStopped)
            return DiskResult::done;
        if (end.stoppedBy) {
            tellAll({file}, *end.stoppedBy);
            return *end.stoppedBy;
        }
        std::string contents;
        DiskResult result = disk.read(homes.from.at(file.name), largestFile, contents);
        // Somebody has deleted or renamed it just now, or its folder. The next look tells.
        if (result == DiskResult::missing || (result == DiskResult::unreachable && isThere(homes.from)))
            return result;
        if (result == DiskResult::done) {
            if (checksumOf(contents) != file.content)
                file.changed = dateNow(file.name);
            result = bring(file, contents, lastPlace);
        }
        if (result == DiskResult::done || result == DiskResult::taken)
            return result;
        tellAll({file}, result);
        const bool isGone = result == DiskResult::unreachable && !(isThere(homes.from) && isThere(homes.to));
        if (result == DiskResult::full || isGone)
            end.stoppedBy = result;
        return result;
    }

    bool isThere(const HomeOfSongs& home) const { return disk.look(home.folder) == Found::folder; }

    std::optional<fs::file_time_type> dateNow(const std::string& name) const
    {
        const std::string folder = folderOfName(name);
        std::vector<FileInFolder> files;
        static_cast<void>(disk.list(homes.from.at(folder), files)); // A song with a new date is still better than none.
        const auto file =
            std::ranges::find_if(files, [&](const FileInFolder& each) { return joined(folder, each.name) == name; });
        return file == files.end() ? std::nullopt : file->changed;
    }

    DiskResult bring(const FoundFile& file, const std::string& contents, int lastPlace)
    {
        if (const DiskResult made = disk.makeFolder(homes.to.at(folderOfName(file.name))); made != DiskResult::done)
            return made;
        removeUnfinished(file.name, contents);
        for (int place = 1; place <= lastPlace; ++place) {
            const std::string name = nameInRow(file.name, place);
            if (place > 1 && isStillToCome(name))
                continue;
            const DiskResult result = putAt(file, contents, name);
            if (result == DiskResult::done)
                noteBrought({file.name, name}, checksumOf(contents));
            if (result != DiskResult::taken)
                return result;
        }
        return DiskResult::taken;
    }

    /// Whether another file there has this name, so that it stays free for that one.
    bool isStillToCome(const std::string& name) const
    {
        const FolderNote::Unfinished& list = *homes.note.unfinished;
        const std::string small = withSmallLetters(name);
        const auto isThis = [&](const std::string& each) { return withSmallLetters(each) == small; };
        return std::ranges::any_of(list.notReadable, isThis) ||
               std::ranges::any_of(list.files, [&](const auto& each) { return isThis(each.first); });
    }

    /// done when the file has this name now, or had it already.
    DiskResult putAt(const FoundFile& file, const std::string& contents, const std::string& name)
    {
        const fs::path target = homes.to.at(name);
        Found found = disk.look(target);
        if (found == Found::nothing) {
            if (const DiskResult written = write(file, contents, target); written != DiskResult::taken)
                return written;
            found = disk.look(target);
        }
        if (found == Found::folder || hasComeAs(name))
            return DiskResult::taken;
        // When it cannot be read, nobody knows whether it is the same. Then a later start brings it.
        Checksum there;
        if (const DiskResult read = disk.checksum(target, there); read != DiskResult::done)
            return read;
        return there == checksumOf(contents) ? DiskResult::done : DiskResult::taken;
    }

    /// Another file from there, perhaps with the same content, so that two do not become one.
    bool hasComeAs(const std::string& name) const
    {
        const auto isThis = [&](const NewName& each) { return withSmallLetters(each.got) == withSmallLetters(name); };
        return std::ranges::any_of(homes.note.unfinished->names, isThis);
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
        addToNote(broughtLine(name, content));
        homes.note.unfinished->files.erase(name.wanted);
        homes.note.unfinished->names.push_back(name);
        homes.known.insert(content);
        ++end.files;
        if (name.got != name.wanted)
            end.newNames.push_back(name);
    }

    void finish(const FoundFiles& there)
    {
        end.isComplete = true;
        if (!homes.note.unfinished && !homes.hasNews(there))
            return;
        static_cast<void>(disk.makeFolder(homes.to.folder)); // If that fails, writing fails too.
        addToNote(homes.whatIsKnownThere() + finishedLine(homes.from.folder, homes.toNote(there)));
    }

    Disk& disk;
    Homes& homes;
    BroughtOver& end;
    std::string notWritten; ///< Lines that the note does not have yet.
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
        found.notReadable.push_back({noteIn(to.folder), read, {}});
    if (read != DiskResult::done || homes.hasNothingToBring())
        return found;
    if (!homes.areSame) {
        found.notReadable.push_back({homes.from.folder, DiskResult::failed, {}});
        return found;
    }
    homes.lookHere();
    const FoundFiles there = homes.lookThere();
    if (homes.here.wasStopped || there.wasStopped)
        return found;
    const Missing missing = homes.missingOf(there);
    found.files = namesOf(missing.files);
    found.notReadable = missing.whyNotReadable();
    if (!there.isThere && !homes.note.unfinished && !isDeleted(disk, homes.from.folder))
        found.notReadable.push_back({homes.from.folder, DiskResult::unreachable, {}});
    // Whoever has brought songs over or said No once has a copy that is not new, also without a song in it.
    const bool isNewCopy =
        homes.note.known.empty() && (!homes.here.isThere || disk.look(to.at(songsInHome)) == Found::nothing);
    if (homes.note.unfinished || (!found.files.empty() && isNewCopy && !isOnRemovableDrive))
        found.next = Next::bring;
    else if (!found.files.empty())
        found.next = Next::ask;
    else if (there.isThere && missing.isEmpty() && homes.hasNews(there))
        found.next = Next::remember;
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
        std::ranges::copy_if(homes.note.unfinished->names, std::back_inserter(end.newNames),
                             [](const NewName& name) { return name.got != name.wanted; });
    end.isComplete = homes.hasNothingToBring();
    if (end.isComplete)
        return end;
    if (!homes.areSame) {
        end.stoppedBy = DiskResult::failed;
        end.missing.push_back({homes.from.folder, DiskResult::failed, {}});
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
    const Missing missing = homes.missingOf(there);
    std::set<fs::path> left;
    for (const FoundFile& file : missing.files)
        left.insert(homes.from.at(file.name));
    for (const NotBrought& each : there.isThere ? missing.whyNotReadable() : homes.listed())
        left.insert(each.file);
    static_cast<void>(disk.makeFolder(to.folder));
    // If this fails, the app asks again.
    const std::string lines = there.isThere ? homes.whatIsKnownThere() : "";
    static_cast<void>(addToFolderNote(disk, to.folder, lines + finishedLine(homes.from.folder, homes.toNote(there))));
    return {left.begin(), left.end()};
}

} // namespace iconsequence
