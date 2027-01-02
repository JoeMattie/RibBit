#include "songfile/storage/BringOver.h"

#include "songfile/format/CleanText.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/FileLimits.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <string_view>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view songTemplate = "Songs/_template.rib";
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

/// The songs, sounds and presets in a home folder.
struct FoundFiles {
    bool isThere = false;    ///< The home folder itself.
    bool wasStopped = false; ///< Then this says nothing about what is there.
    std::optional<std::string> templateBytes;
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

/// Up to macOS 13, "Bus.rib" is called ".Bus.rib.icloud" while it is only in iCloud. Empty for every other name.
std::string nameInCloud(std::string_view fileName)
{
    constexpr std::string_view ending = ".icloud";
    if (!fileName.starts_with('.') || !fileName.ends_with(ending) || fileName.size() <= ending.size())
        return {};
    return std::string(fileName.substr(1, fileName.size() - ending.size() - 1));
}

bool isNothing(DiskResult result)
{
    return result == DiskResult::missing || result == DiskResult::unreachable;
}

/// A link that leads to something deleted, when it has just led to nothing. Its drive can have been out for a moment
/// only, so look comes once more at the end.
bool leadsToSomethingDeleted(Disk& disk, const fs::path& link, const std::function<DiskResult()>& look)
{
    std::vector<std::string> away;
    return disk.isLink(link) && disk.listLinksToMissingDrives(link.parent_path(), away) == DiskResult::done &&
           std::ranges::find(away, textOf(link.filename())) == away.end() && isNothing(look());
}

/// Walks through the folders that can hold songs of ours, and reads what a person has made in them.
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
        for (const std::string_view part : partsOfHome)
            look(std::string(part), Depth::all);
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
        std::map<std::string, std::optional<fs::file_time_type>> files;
        std::set<std::string> further;
        if (const DiskResult listed = list(name, depth, files, further); listed != DiskResult::done)
            cannotList(name, listed);
        for (const auto& [file, changed] : files)
            lookAtFile(name, file, changed);
        for (const std::string& each : further)
            if (depth == Depth::onlyThis) // Its name says that it is a song. If it is a folder, it is not for us.
                lookAtFile(name, each, std::nullopt);
            else if (depth == Depth::all || withSmallLetters(each) != withSmallLetters(exportsInHome))
                look(joined(name, each), Depth::all);
    }

    /// further has the folders, and the links to a drive that is out: each of them may lead to a song or to a folder
    /// with songs. When the drive is out for a moment, a link can be missing in any one of the lists. So the first two
    /// come once more.
    DiskResult list(const std::string& name, Depth depth,
                    std::map<std::string, std::optional<fs::file_time_type>>& files, std::set<std::string>& further)
    {
        const fs::path folder = home.at(name);
        std::vector<FileInFolder> someFiles;
        std::vector<std::string> some;
        DiskResult listed = DiskResult::done;
        for (const bool isFirst : {true, false}) {
            listed = disk.list(folder, someFiles);
            for (const FileInFolder& file : someFiles)
                if (auto& changed = files[file.name]; file.changed)
                    changed = file.changed;
            if (listed == DiskResult::done && depth != Depth::onlyThis) {
                listed = disk.listFolders(folder, some);
                further.insert(some.begin(), some.end());
            }
            if (listed == DiskResult::done && isFirst) {
                listed = disk.listLinksToMissingDrives(folder, some);
                if (depth == Depth::onlyThis) // Then folders do not count, and only the name of a link says what it is.
                    std::erase_if(some, [](const std::string& link) { return !isNamedLikeOurs(link); });
                further.insert(some.begin(), some.end());
            }
            if (listed != DiskResult::done)
                break;
        }
        // What nobody may look into is in both. Without the name of a song it must be a folder.
        std::erase_if(further, [&](const std::string& each) { return files.contains(each) && isNamedLikeOurs(each); });
        return listed;
    }

    void lookAtFile(const std::string& folder, const std::string& file, std::optional<fs::file_time_type> changed)
    {
        const std::string name = joined(folder, file);
        if (isNamedLikeOurs(file))
            read(name, changed);
        else if (const std::string itsName = nameInCloud(file); isNamedLikeOurs(itsName))
            found.notReadable.push_back({joined(folder, itsName), DiskResult::failed, {}});
        else if (file.ends_with(unfinishedEnding))
            found.unfinished.push_back(name);
    }

    void cannotList(const std::string& folder, DiskResult why)
    {
        const fs::path path = home.at(folder);
        std::vector<FileInFolder> files;
        const auto listAgain = [&] {
            const DiskResult listed = disk.list(path, files);
            return isNothing(listed) && disk.sizeOf(path) ? DiskResult::failed : listed; // It is a song and no folder.
        };
        // Often nobody has made it yet, or somebody has deleted a folder in which a song was saved once.
        if (!isDeleted(disk, path) && !leadsToSomethingDeleted(disk, path, listAgain))
            found.notReadable.push_back({folder, why == DiskResult::missing ? DiskResult::unreachable : why, {}});
    }

    void read(const std::string& name, std::optional<fs::file_time_type> changed)
    {
        found.wasStopped = found.wasStopped || (goOn && !goOn());
        if (found.wasStopped)
            return;
        const fs::path path = home.at(name);
        std::string contents;
        DiskResult result = disk.read(path, largestFile, contents);
        const auto readAgain = [&] { return result = disk.read(path, largestFile, contents); };
        if (isNothing(result) && leadsToSomethingDeleted(disk, path, readAgain))
            return;
        if (result == DiskResult::missing && disk.isLink(path))
            result = DiskResult::unreachable;
        if (result == DiskResult::done) {
            found.files.push_back({name, changed, checksumOf(contents)});
            if (name == songTemplate)
                found.templateBytes = std::move(contents);
        }
        // One that is too big belongs to another program with the same ending.
        else if (result != DiskResult::missing && result != DiskResult::tooBig)
            found.notReadable.push_back({name, result, disk.sizeOf(path)});
    }

    Disk& disk;
    const GoOn& goOn;
    const HomeOfSongs home;
    const fs::path own;
    const fs::path other;
    std::set<fs::path> lookedAt;
    FoundFiles found;
};

/// Something in this list that nobody can read, and that could have this content.
const NotReadable* whatCouldBe(const std::vector<NotReadable>& all, const Checksum& content)
{
    const auto fits = [&](const NotReadable& each) { return !each.size || *each.size == content.size; };
    const auto found = std::ranges::find_if(all, fits);
    return found == all.end() ? nullptr : &*found;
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

/// Whether one of the names is a folder around this one. The home folder itself is the empty name.
template <typename Names>
bool isInsideAny(const Names& names, std::string name)
{
    while (!name.empty()) {
        name = folderOfName(name);
        if (names.contains(name))
            return true;
    }
    return false;
}

/// What is in the other home folder and not in this one.
struct Missing {
    std::vector<FoundFile> files;
    std::map<std::string, NotBrought> notReadable; ///< Nobody can say whether these are missing.
    /// What the list has in a folder that is closed now. Without its content if nobody could ever read it.
    std::map<std::string, std::optional<Checksum>> hidden;

    bool isWaiting() const { return !notReadable.empty() || !hidden.empty(); }
    bool isEmpty() const { return files.empty() && !isWaiting(); }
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
    Homes(Disk& usedDisk, const GoOn& usedGoOn, HomeOfSongs target, const UserFolders& user, Known itsKnown)
        : disk(usedDisk), goOn(usedGoOn), to(std::move(target)), folderNames(usedDisk, user), whatWasHere(itsKnown)
    {
    }

    /// Afterwards, from is the folder where an earlier start has not finished, if there is one.
    DiskResult readNotes(const HomeOfSongs& wanted)
    {
        const DiskResult result = readFolderNote(disk, to.folder, note);
        const auto now = note.unfinished ? whereItIsNow(*note.unfinished, wanted) : wanted;
        if (!now) { // It is on another account, so this one must not look for it.
            from = {pathOf(note.unfinished->from.name), note.unfinished->isOnlyOurs};
            fromInNote = note.unfinished->from;
            areSame = false;
            return result;
        }
        from = *now;
        fromInNote = folderNames.nameOf(from.folder);
        noteThereIsReadable = readFolderNote(disk, from.folder, noteThere) == DiskResult::done;
        isAway = disk.look(from.folder) != Found::folder;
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
        if (!here.isThere && !isDeleted(disk, to.folder)) // Its drive is out, so any song could be in there.
            here.notReadable.push_back({"", DiskResult::unreachable, {}});
        known = here.contents();
        if (whatWasHere == Known::comesBack)
            return;
        known.insert(note.known.begin(), note.known.end());
        // If somebody goes back to an old state in that folder, it counts, also when other releases have given it up.
        for (const auto& [home, mark, contents] : note.knownThrough)
            if (!isFrom(home, mark))
                knownThrough.insert(contents.begin(), contents.end());
        for (const FolderNote::Refused& each : refusalsIn(note))
            if (isAbout(each)) {
                refused.insert(each.contents.begin(), each.contents.end());
                refusedNames.insert(each.notReadable.begin(), each.notReadable.end());
            }
    }

    FoundFiles lookThere()
    {
        if (isAway || isAnother.value_or(false) || areSame.value_or(false))
            return {};
        FoundFiles there = Walk(disk, goOn, from, to).walk(noteThere.otherFolders);
        if (there.wasStopped || !there.isThere)
            return there;
        if (!isAnother) {
            isAnother = note.unfinished && !isTheSameAsBefore(*note.unfinished, there);
            if (asked && (asked->mark != noteThere.mark || !isTheSameAsBefore(*asked, there)))
                asked.emplace(); // The answer was about another folder.
        }
        // Somebody can put another stick in at any moment, also after some songs have come. Only a mark tells that.
        const bool canTell = !noteThere.mark.empty() || (noteThereIsReadable && !from.isOnlyOurs);
        const bool wasExchanged = canTell && markOf(disk, from.folder) != noteThere.mark;
        if (*isAnother || wasExchanged)
            return {};
        if (!noteThereIsReadable)
            there.notReadable.push_back({nameOfNote(), DiskResult::failed, {}});
        return there;
    }

    bool isOldTemplate(const FoundFile& file) const
    {
        return whatWasHere == Known::staysAway && file.name == songTemplate;
    }

    bool alreadyHere(const FoundFile& file, const FoundFiles& there) const
    {
        if (!isOldTemplate(file) || !here.templateBytes || !there.templateBytes)
            return known.contains(file.content);
        if (*here.templateBytes == *there.templateBytes || note.known.contains(file.content))
            return true;
        // An earlier import may have kept it under another name.
        return std::ranges::any_of(here.files, [&](const FoundFile& other) {
            return other.name != songTemplate && other.content == file.content;
        });
    }

    Missing missingOf(const FoundFiles& there) const
    {
        Missing missing;
        const FolderNote::Unfinished* const agreed = whatIsAgreed();
        if (agreed || note.unfinished)
            missing.hidden = hiddenOf(agreed ? *agreed : *note.unfinished, there);
        // Somebody can have said No to a closed folder and Yes to its songs when it was open. Now it is closed again.
        const auto hasOneToCome = [&](const std::string& closed) {
            return std::ranges::any_of(missing.hidden, [&](const auto& each) { return hides(closed, each.first); });
        };
        for (const auto& [name, why, size] : there.notReadable)
            if (!refusedNames.contains(name) || hasOneToCome(name))
                missing.notReadable[name] = {placeThere(name), why, {}};
        for (const FoundFile& file : there.files) {
            const bool wasListed = isListed(file); // Two equal files both come if they were found together.
            if (!wasListed && (alreadyHere(file, there) || knownThrough.contains(file.content) ||
                               refused.contains(file.content)))
                continue;
            // A song that was lost can come twice rather than not at all.
            const bool mustBeSure = wasListed || whatWasHere == Known::comesBack;
            const NotReadable* perhaps = mustBeSure ? nullptr : whatCouldBe(here.notReadable, file.content);
            if (perhaps)
                missing.notReadable[file.name] = {from.at(file.name), perhaps->why, to.at(perhaps->name), file.content};
            else
                missing.files.push_back(file);
        }
        return missing;
    }

    /// Only what somebody was asked about may come, or what was there when it came without a question. This takes out
    /// the rest, and the app asks about that. What nobody could read then counts by its name, because the app has told
    /// it. Everything else counts by its content.
    Missing takeOutStrangers(Missing& missing) const
    {
        Missing strangers;
        const FolderNote::Unfinished* const list = whatIsAgreed();
        if (!list)
            return strangers;
        const bool hidFolders = list->notReadable.contains(nameOfNote()); // Those that only the note there names.
        const auto wasUnread = [&](const std::string& name) {
            return list->notReadable.contains(name) || isInsideAny(list->notReadable, name) ||
                   (hidFolders && noteThere.otherFolders.contains(folderOfName(name)));
        };
        const auto isStranger = [&](const std::string& name, const std::optional<Checksum>& content) {
            return !wasUnread(name) && !(content && list->contents.contains(*content));
        };
        const auto rest = std::ranges::stable_partition(
            missing.files, [&](const FoundFile& file) { return !isStranger(file.name, file.content); });
        strangers.files.assign(rest.begin(), rest.end());
        missing.files.erase(rest.begin(), rest.end());
        std::erase_if(missing.notReadable, [&](const auto& each) {
            return isStranger(each.first, each.second.content) && strangers.notReadable.insert(each).second;
        });
        return strangers; // What is hidden is on that list, so somebody was asked about it.
    }

    /// What cannot come while that folder is not there, as far as an earlier start has noted it.
    std::vector<NotBrought> missingWithoutFolder() const
    {
        std::map<std::string, std::optional<Checksum>> names;
        if (note.unfinished) {
            for (const std::string& name : note.unfinished->notReadable)
                names[name];
            for (const auto& [name, content] : note.unfinished->files)
                names[name] = content;
        } else if (!isDeleted(disk, from.folder) && !refusedNames.contains("")) {
            names[""];
        }
        std::vector<NotBrought> all;
        for (const auto& [name, content] : names)
            all.push_back({placeThere(name), DiskResult::unreachable, {}, content});
        return all;
    }

    /// What no start could read, and what is not in that folder any more.
    std::vector<NotBrought> goneUnread(const FoundFiles& there) const
    {
        std::vector<NotBrought> gone;
        std::map<std::string, NotReadable> told;
        for (const NotReadable& each : there.notReadable)
            told.insert({each.name, each});
        const auto isTold = [&](const std::string& name) { return told.contains(name) || isInsideAny(told, name); };
        const auto isGone = [&](const std::string& name) {
            return name != nameOfNote() && !isTold(name) && isFileDeleted(disk, from.at(name));
        };
        if (note.unfinished)
            for (const std::string& name : note.unfinished->notReadable)
                if (isGone(name))
                    gone.push_back({from.at(name), DiskResult::missing, {}});
        return gone;
    }

    FolderNote::Unfinished listOf(const Missing& missing, bool isAgreed) const
    {
        FolderNote::Unfinished list;
        list.from = fromInNote;
        list.isOnlyOurs = from.isOnlyOurs;
        list.mark = noteThere.mark;
        list.isAgreed = isAgreed || wasAgreed();
        for (const FoundFile& file : missing.files) {
            list.files[file.name] = file.content;
            list.contents.insert(file.content);
        }
        for (const auto& [name, why] : missing.notReadable)
            list.notReadable.insert(name);
        for (const auto& [name, content] : missing.hidden) {
            if (!content) {
                list.notReadable.insert(name);
                continue;
            }
            list.files[name] = *content;
            list.contents.insert(*content);
        }
        return list;
    }

    /// Somebody has agreed, or did not have to. If the folder on the list had no mark, that was not about one with a
    /// mark, and without any song that could be read, nobody knows whether it is the same one. It probably is, but
    /// another copy of the app can also lie in its place now.
    bool wasAgreed() const
    {
        const auto& list = note.unfinished;
        return list && list->isAgreed &&
               (!list->mark.empty() || (noteThere.mark.empty() && !list->contents.empty()));
    }

    /// Nothing if whatever is there may come.
    const FolderNote::Unfinished* whatIsAgreed() const
    {
        return wasAgreed() ? &*note.unfinished : asked ? &*asked : nullptr;
    }

    /// No start has noted a list here, and nobody has said No, also not in a release before this one. What nobody can
    /// read may be a No.
    bool isNew() const
    {
        const bool hasNo = !refusalsIn(note).empty() || !refusalsIn(noteThere).empty() || !noteThereIsReadable;
        return note.known.empty() && !note.unfinished && !hasNo;
    }

    /// Other folders that somebody has given up while nobody could read what they knew.
    std::vector<fs::path> givenUpUnread() const
    {
        std::set<fs::path> folders;
        for (const FolderNote::Refused& no : refusalsIn(note)) {
            const bool wasUnread = no.notReadable.contains("") || no.notReadable.contains(nameOfNote());
            if (wasUnread && !isFrom(no.home, no.mark))
                folders.insert(folderNames.find(no.home).value_or(pathOf(no.home.name)));
        }
        return {folders.begin(), folders.end()};
    }

    bool isNoted(const FolderNote::Unfinished& list) const
    {
        const auto& last = note.unfinished;
        return last && last->from == list.from && last->mark == list.mark &&
               last->isAgreed == list.isAgreed && last->files == list.files && last->notReadable == list.notReadable;
    }

    /// Whether the note here must change although no song can come.
    bool hasNews(const FoundFiles& there, const Missing& missing) const
    {
        const bool isListNoted = missing.isEmpty() ? !note.unfinished : isNoted(listOf(missing, false));
        return !isListNoted || !whatIsKnown(there).empty();
    }

    /// The lines that the note here does not have yet about songs that need not come, whatever is still missing: those
    /// that have been in both folders, and what that folder knew about songs from others.
    std::string whatIsKnown(const FoundFiles& there) const
    {
        std::set<Checksum> inBoth = there.contents();
        std::erase_if(inBoth,
                      [&](const Checksum& each) { return !known.contains(each) || note.known.contains(each); });
        return whatIsKnownThere(there) + (inBoth.empty() ? std::string() : knownLine(fromInNote, inBoth));
    }

    /// The answer No to what an earlier look has found, as lines for the note here.
    std::string refusal(const FoundFiles& there, const Missing& missing, const SongsElsewhere& found) const
    {
        const auto& list = note.unfinished;
        const FolderNote::Unfinished now = listOf(missing, false);
        std::set<Checksum> contents = there.contents();
        // Not what only another release has given up, because that may still come from that one.
        std::erase_if(contents,
                      [&](const Checksum& each) { return knownThrough.contains(each) && !known.contains(each); });
        if (list)
            contents.insert(list->contents.begin(), list->contents.end());
        // Nobody has said No to a song that was saved since then, or that waits in a folder that cannot be opened.
        const std::set<Checksum> told = found.contents();
        std::erase_if(contents, [&](const Checksum& each) {
            return now.contents.contains(each) || found.asked.contents.contains(each);
        });
        contents.insert(told.begin(), told.end());
        std::set<std::string> names = list && !there.isThere ? list->notReadable : now.notReadable;
        std::erase_if(names, [&](const std::string& name) { return !tells(found.notReadable, placeThere(name)); });
        if (!there.isThere) {
            names.insert(""); // The app does not tell again that this folder is not there.
            const std::string& mark = found.asked.mark.empty() ? from.mark : found.asked.mark;
            return refusedLine({fromInNote, list ? list->mark : mark, contents, names});
        }
        return whatIsKnownThere(there) + knownLine(fromInNote, contents) +
               refusedLine({fromInNote, noteThere.mark, {}, names});
    }

    /// Whether an answer to what an earlier look has found is about this folder. Another copy of the app can have begun
    /// with another one since then.
    bool isWhatWasFound(const SongsElsewhere& found) const
    {
        const bool wasSeen = !found.asked.from.name.empty();
        return wasSeen && (found.from.folder == from.folder || found.asked.from == fromInNote);
    }

    static bool tells(const std::vector<NotBrought>& all, const fs::path& file)
    {
        return std::ranges::any_of(all, [&](const NotBrought& each) { return each.file == file; });
    }

    Disk& disk;
    const GoOn& goOn;
    const HomeOfSongs to;
    FolderNames folderNames;
    const Known whatWasHere;
    HomeOfSongs from;
    NotedFolder fromInNote; ///< The same folder.
    FolderNote note;
    FolderNote noteThere;
    bool noteThereIsReadable = false;
    std::optional<bool> areSame; ///< Without an answer nothing is copied, because it could go beside itself.
    FoundFiles here;
    std::set<Checksum> known;           ///< What has been here.
    std::set<Checksum> knownThrough;    ///< What another release has had. This and known must not come again.
    std::set<Checksum> refused;         ///< What somebody did not want from there.
    std::set<std::string> refusedNames; ///< The same, but nobody could read it then.

    /// What the question was about, if it was not noted. Nothing counts as asked if it is another folder by now.
    std::optional<FolderNote::Unfinished> asked;

private:
    /// Whatever cannot be read now can have the rest of the list in it, or be a part of it.
    static std::map<std::string, std::optional<Checksum>> hiddenOf(const FolderNote::Unfinished& list,
                                                                   const FoundFiles& there)
    {
        std::map<std::string, std::optional<Checksum>> hidden;
        for (const std::string& name : list.notReadable)
            hidden[name];
        for (const auto& [name, content] : list.files)
            hidden[name] = content;
        for (const FoundFile& file : there.files)
            hidden.erase(file.name);
        std::set<std::string> closed;
        std::ranges::transform(there.notReadable, std::inserter(closed, closed.end()), &NotReadable::name);
        const bool isNoteClosed = closed.contains(nameOfNote());
        std::erase_if(hidden, [&](const auto& each) {
            const auto& [name, content] = each;
            const bool isThis = closed.contains(name); // It is told already, but perhaps not what was in it.
            return isThis ? !content : !isInsideAny(closed, name) && !(isNoteClosed && !isInPartOfHome(name));
        });
        return hidden;
    }

    /// Whether nobody can read a song with this name while that file or folder is closed.
    static bool hides(const std::string& closed, const std::string& name)
    {
        return closed == name || isInsideAny(std::set{closed}, name) ||
               (closed == nameOfNote() && !isInPartOfHome(name));
    }

    /// Whether this is the folder from which songs are to come. With a mark, only a folder with the same one is. While
    /// its drive is out, nobody can read the mark there. If it is not known from before, only the path is left.
    bool isFrom(const NotedFolder& home, const std::string& mark) const
    {
        if (!mark.empty() && (!isAway || !from.mark.empty()))
            return mark == (isAway ? from.mark : noteThere.mark);
        if (home == fromInNote) // Nobody finds the name for a fingerprint while the folder around it is out.
            return true;
        const auto folder = folderNames.find(home);
        return folder && disk.isSameFile(*folder, from.folder).value_or(false);
    }

    /// If the folder had no mark when somebody said No and has one now, another copy of the app can lie in its place.
    bool isAbout(const FolderNote::Refused& no) const
    {
        return isFrom(no.home, no.mark) && (isAway || no.mark == noteThere.mark);
    }

    static std::string nameOfNote() { return textOf(noteIn({})); }

    /// Without its note nobody knows in which other folders songs are. So they can be anywhere in there.
    fs::path placeThere(const std::string& name) const { return name == nameOfNote() ? from.folder : from.at(name); }

    std::string whatIsKnownThere(const FoundFiles& there) const
    {
        FolderNote::KnownThrough all{fromInNote, noteThere.mark, noteThere.known};
        for (const auto& through : noteThere.knownThrough)
            all.contents.insert(through.contents.begin(), through.contents.end());
        // Nobody has given up a song that is still there, or that may only be unreadable. If it never comes from there,
        // others may have it.
        const std::set<Checksum> still = there.contents();
        std::erase_if(all.contents, [&](const Checksum& each) {
            return still.contains(each) || whatCouldBe(there.notReadable, each) != nullptr;
        });
        for (const auto& [home, mark, contents] : note.knownThrough)
            if (home == all.home && mark == all.mark)
                std::erase_if(all.contents, [&](const Checksum& each) { return contents.contains(each); });
        return (all.contents.empty() ? std::string() : knownThroughLine(all)) + whatWasRefusedThere();
    }

    /// Whoever said No in the last release does not want to say it again in this one. But that one can also have heard
    /// of a No about its own songs, if somebody went back to it. That is no reason to leave them there.
    std::string whatWasRefusedThere() const
    {
        const std::vector<FolderNote::Refused> ours = refusalsIn(note);
        std::string lines;
        for (FolderNote::Refused each : refusalsIn(noteThere)) {
            if (isFrom(each.home, each.mark))
                continue;
            bool isFirst = true; // Also a No without any song in it counts, because the app always asks after that.
            for (const auto& [home, mark, contents, names] : ours) {
                if (home != each.home || mark != each.mark)
                    continue;
                isFirst = false;
                std::erase_if(each.contents, [&](const Checksum& content) { return contents.contains(content); });
                std::erase_if(each.notReadable, [&](const std::string& name) { return names.contains(name); });
            }
            if (isFirst || !each.contents.empty() || !each.notReadable.empty())
                lines += refusedThroughLine(each);
        }
        return lines;
    }

    static std::vector<FolderNote::Refused> refusalsIn(const FolderNote& its)
    {
        std::vector<FolderNote::Refused> all = its.refused;
        all.insert(all.end(), its.refusedThrough.begin(), its.refusedThrough.end());
        return all;
    }

    /// The folder of an earlier start can have been moved, or its stick has another letter. Then it is the wanted one
    /// if that has its mark. Nothing if it is on another account.
    std::optional<HomeOfSongs> whereItIsNow(const FolderNote::Unfinished& begun, const HomeOfSongs& wanted) const
    {
        const auto before = folderNames.find(begun.from);
        const bool isMoved = !begun.mark.empty() && begun.mark != note.mark &&
                             (!before || markOf(disk, *before) != begun.mark) &&
                             markOf(disk, wanted.folder) == begun.mark;
        // While a drive is out, nobody finds the name for a fingerprint in the path, but it can be the wanted one.
        if (isMoved || folderNames.nameOf(wanted.folder) == begun.from)
            return HomeOfSongs{wanted.folder, begun.isOnlyOurs || wanted.isOnlyOurs, begun.mark};
        return before ? std::optional(HomeOfSongs{*before, begun.isOnlyOurs, begun.mark}) : std::nullopt;
    }

    /// Another stick can have the same letter now. If the folder had no mark, it is the same one if it has a song that
    /// was on the list. If nobody could read any of them, its place is enough, and somebody has to agree once more. The
    /// place is also enough for Documents, where somebody can have changed or deleted all songs from the list.
    bool isTheSameAsBefore(const FolderNote::Unfinished& begun, const FoundFiles& there) const
    {
        if (!begun.mark.empty())
            return begun.mark == noteThere.mark;
        if (from.isOnlyOurs)
            return true;
        const auto wasListed = [&](const FoundFile& file) { return begun.contents.contains(file.content); };
        return begun.contents.empty() || std::ranges::any_of(there.files, wasListed);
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

    bool isAway = true;            ///< The folder from which songs are to come is not there.
    std::optional<bool> isAnother; ///< The folder there is not the one from which an earlier start has begun.
};

std::vector<std::string> namesOf(const std::vector<FoundFile>& files)
{
    std::vector<std::string> names;
    std::ranges::transform(files, std::back_inserter(names), &FoundFile::name);
    return names;
}

/// Cuts the name of a file between two letters, so that the end fits. No drive takes more than 255 letters, and some
/// count bytes.
std::string cutFor(const std::string& end, std::string start)
{
    const std::string folder = folderOfName(start);
    std::size_t length = (folder.empty() ? 0 : folder.size() + 1) + 255 - end.size();
    if (length >= start.size())
        return start;
    while ((static_cast<unsigned char>(start[length]) & 0xc0) == 0x80)
        --length;
    start.resize(length);
    return start;
}

/// The name itself comes first, and then "Bus 2", "Bus 3" and so on. "Bus 2" goes on with "Bus 3", but "Tour 2024" with
/// "Tour 2024 2".
std::string nameInRow(const std::string& name, int place, bool isTemplate = false)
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
    const std::string end = (isTemplate ? "" : " ") + std::to_string(number) + name.substr(ending);
    return cutFor(end, start) + end;
}

/// The beginning of the name that a file has while it is written.
std::string unfinishedStart(const std::string& name)
{
    const std::string folder = folderOfName(name);
    const std::string file = name.substr(folder.empty() ? 0 : folder.size() + 1);
    // As for a save, so that it is not too long for the drive.
    return joined(folder, std::string(firstCharacters(file.substr(0, file.rfind('.')), 50)) + " ");
}

/// Notes what is missing, and copies it if somebody has agreed. Only one copy of the app does this at a time.
class Copying {
public:
    Copying(Homes& usedHomes, bool itIsAgreed, bool itLeavesUnread, BroughtOver& itsEnd)
        : disk(usedHomes.disk), homes(usedHomes), isAgreed(itIsAgreed), leavesUnread(itLeavesUnread), end(itsEnd)
    {
    }

    void run()
    {
        noteAndCopy();
        if (notWritten.empty())
            return;
        end.isComplete = false; // Until the note has them, a song that somebody deletes here would come again.
        end.stoppedBy = end.stoppedBy.value_or(whyNotWritten);
    }

private:
    void noteAndCopy()
    {
        for (int round = 1;; ++round) {
            const FoundFiles there = homes.lookThere();
            if (there.wasStopped)
                return;
            if (!there.isThere)
                return allAreMissing();
            Missing missing = homes.missingOf(there);
            end.missing = missing.whyNotReadable();
            Missing strangers = homes.takeOutStrangers(missing);
            if (leavesUnread && missing.files.empty() && strangers.files.empty())
                return endList(there);
            if (!strangers.files.empty() ? missing.files.empty() : strangers.isWaiting() && missing.isEmpty())
                return leaveForQuestion(there, std::move(missing), std::move(strangers));
            if (missing.isEmpty())
                return finish(there);
            if (!noteWhatIsToCome(missing))
                return;
            addToNote(homes.whatIsKnown(there));
            if (!isAgreed)
                return;
            if (round > mostRounds) // They get other names all the time.
                return tellAll(missing.files, DiskResult::inUse);
            mustLookAgain = false;
            const std::size_t unread = end.missing.size();
            copy(missing.files);
            if (wasStopped)
                return;
            if ((missing.isWaiting() || end.missing.size() > unread) && !mustLookAgain)
                return tellAll(strangers.files, DiskResult::failed); // They wait for the others.
        }
    }

    /// All that somebody has agreed to is here, as far as it could be read. The next look asks about the rest. One line
    /// ends the old list and begins the new one, so that a full drive cannot take only a part of that.
    void leaveForQuestion(const FoundFiles& there, Missing missing, Missing strangers)
    {
        strangers.notReadable.merge(missing.notReadable);
        strangers.hidden.merge(missing.hidden);
        FolderNote::Unfinished list = homes.listOf(strangers, false);
        list.isAgreed = false;
        end.isComplete = end.missing.empty();
        end.contents = whatWasToCome();
        end.othersAreThere = !strangers.files.empty();
        end.stoppedBy.reset();
        addToNote(homes.whatIsKnown(there) + toBringLine(list));
    }

    std::set<Checksum> whatWasToCome() const
    {
        const auto& list = homes.note.unfinished;
        return list && list->isAgreed ? list->contents : std::set<Checksum>();
    }

    void allAreMissing()
    {
        end.missing = homes.missingWithoutFolder();
        end.isComplete = homes.note.unfinished && end.missing.empty();
        if (end.isComplete)
            return addToNote(finishedLine(homes.fromInNote));
        end.stoppedBy = DiskResult::unreachable;
        if (end.missing.empty())
            end.missing.push_back({homes.from.folder, DiskResult::unreachable, {}});
    }

    void tellAll(const std::vector<FoundFile>& files, DiskResult why)
    {
        for (const FoundFile& file : files)
            end.missing.push_back({homes.from.at(file.name), why, {}, file.content});
    }

    /// This comes before anything else, because the next start must go on although there is a Songs folder by then.
    bool noteWhatIsToCome(const Missing& missing)
    {
        const FolderNote::Unfinished list = homes.listOf(missing, isAgreed);
        DiskResult result = disk.makeFolder(homes.to.folder);
        if (result == DiskResult::done && !disk.canRenameSafely(homes.to.folder))
            result = DiskResult::failed;
        if (result == DiskResult::done && !homes.isNoted(list)) {
            // What failed before belongs to the list before, so it comes first.
            result = addToFolderNote(disk, homes.to.folder, notWritten + toBringLine(list));
            if (result == DiskResult::done) {
                addLines(homes.note, toBringLine(list));
                notWritten.clear();
            }
        }
        if (result == DiskResult::done)
            return true;
        end.stoppedBy = result;
        tellAll(missing.files, result);
        return false;
    }

    /// If this fails, the lines come along with the next ones. If nothing more comes, the next start finds that all
    /// files are here, and notes them again.
    void addToNote(const std::string& lines)
    {
        addLines(homes.note, lines);
        notWritten += lines;
        if (notWritten.empty())
            return;
        whyNotWritten = addToFolderNote(disk, homes.to.folder, notWritten);
        if (whyNotWritten == DiskResult::done)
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
    DiskResult copy(const FoundFile& file, int lastPlace)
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
        // Somebody has changed, deleted or renamed it just now, or another stick is there. The next look tells.
        const bool isAnother = result == DiskResult::done && checksumOf(contents) != file.content;
        if (isAnother || result == DiskResult::missing ||
            (result == DiskResult::unreachable && isThere(homes.from))) {
            mustLookAgain = true;
            return DiskResult::missing;
        }
        if (result == DiskResult::done)
            result = bring(file, contents, lastPlace);
        if (result == DiskResult::done || result == DiskResult::taken)
            return result;
        end.missing.push_back({homes.from.at(file.name), result, std::exchange(couldBeTheSame, {}), file.content});
        const bool isGone = result == DiskResult::unreachable && !(isThere(homes.from) && isThere(homes.to));
        if (result == DiskResult::full || isGone)
            end.stoppedBy = result;
        return result;
    }

    bool isThere(const HomeOfSongs& home) const { return disk.look(home.folder) == Found::folder; }

    DiskResult bring(const FoundFile& file, const std::string& contents, int lastPlace)
    {
        const std::string folder = folderOfName(file.name);
        std::string folderHere = folder;
        DiskResult made = disk.makeFolder(homes.to.at(folder));
        if (made != DiskResult::done && (folderHere = freeFolder(folder)) != folder)
            made = disk.makeFolder(homes.to.at(folderHere));
        if (made != DiskResult::done)
            return made;
        FoundFile wanted = file;
        wanted.name = joined(folderHere, file.name.substr(folder.empty() ? 0 : folder.size() + 1));
        removeUnfinished(wanted.name, contents);
        for (int place = 1; place <= lastPlace; ++place) {
            const std::string name = nameInRow(wanted.name, place, homes.isOldTemplate(wanted));
            if (name != file.name && isStillToCome(name))
                continue;
            const DiskResult result = putAt(wanted, contents, name);
            if (result == DiskResult::done)
                noteBrought({file.name, name}, checksumOf(contents));
            if (result != DiskResult::taken)
                return result;
        }
        return DiskResult::taken;
    }

    /// A file or a link to something deleted can have the name of a folder here. Then its songs come into "Band 2".
    /// Songs, Sounds and Effects keep their names, because nobody would see what is in "Songs 2".
    std::string freeFolder(const std::string& folder) const
    {
        const auto isIt = [&](std::string_view name) { return withSmallLetters(folder) == withSmallLetters(name); };
        if (folder.empty() || std::ranges::any_of(partsOfHome, isIt))
            return folder;
        const std::string around = folderOfName(folder);
        const std::string wanted = joined(freeFolder(around), folder.substr(around.empty() ? 0 : around.size() + 1));
        std::string name = wanted;
        for (int place = 2; canBeNoFolder(homes.to.at(name)) && place <= longestRow; ++place) {
            name = nameInRow(wanted + ".", place); // As a file with an empty ending.
            name.pop_back();
        }
        return name;
    }

    bool canBeNoFolder(const fs::path& path) const
    {
        if (!disk.isLink(path))
            return disk.look(path) == Found::file;
        std::vector<std::string> names;
        return leadsToSomethingDeleted(disk, path, [&] { return disk.listFolders(path, names); });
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
        if (disk.sizeOf(target).value_or(contents.size()) != contents.size())
            return DiskResult::taken;
        // When it cannot be read, nobody knows whether it is the same. Then a later start brings it.
        Checksum there;
        std::string bytes;
        const bool compareBytes = homes.isOldTemplate(file);
        const auto readTarget = [&] {
            return compareBytes ? disk.read(target, largestFile, bytes) : disk.checksum(target, there);
        };
        DiskResult read = readTarget();
        const auto readAgain = [&] { return read = readTarget(); };
        if (isNothing(read) && leadsToSomethingDeleted(disk, target, readAgain))
            return DiskResult::taken;
        if (read != DiskResult::done) {
            couldBeTheSame = target;
            return read == DiskResult::missing ? DiskResult::unreachable : read; // The song itself is not missing.
        }
        const bool same = compareBytes ? bytes == contents : there == checksumOf(contents);
        return same ? DiskResult::done : DiskResult::taken;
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
        homes.known.insert(content);
        ++end.files;
        if (name.got != name.wanted)
            end.newNames.push_back(name);
    }

    void finish(const FoundFiles& there)
    {
        end.isComplete = true;
        end.contents = whatWasToCome();
        end.stoppedBy.reset(); // Whatever could not come a moment ago is gone now.
        endList(there);
    }

    /// Without a list, no other folder waits for this one.
    void endList(const FoundFiles& there)
    {
        const std::string lines = homes.whatIsKnown(there);
        if (!homes.note.unfinished && lines.empty())
            return;
        static_cast<void>(disk.makeFolder(homes.to.folder)); // If that fails, writing fails too.
        addToNote(homes.note.unfinished ? lines + finishedLine(homes.fromInNote) : lines);
    }

    Disk& disk;
    Homes& homes;
    const bool isAgreed;
    const bool leavesUnread;
    BroughtOver& end;
    std::string notWritten; ///< Lines that the note does not have yet.
    DiskResult whyNotWritten = DiskResult::done;
    fs::path couldBeTheSame; ///< A file here that has the name of the song and cannot be read.
    bool mustLookAgain = false; ///< A song is not what it was a moment ago.
    bool wasStopped = false;
};

} // namespace

BringOver::BringOver(Disk& usedDisk, HomeOfSongs target, UserFolders itsUser, GoOn usedGoOn)
    : disk(usedDisk), to(std::move(target)), user(std::move(itsUser)), goOn(std::move(usedGoOn))
{
}

std::set<Checksum> SongsElsewhere::contents() const
{
    std::set<Checksum> all;
    for (const std::string& name : files)
        if (const auto file = asked.files.find(name); file != asked.files.end())
            all.insert(file->second);
    for (const NotBrought& each : notReadable)
        if (each.content)
            all.insert(*each.content);
    return all;
}

SongsElsewhere BringOver::lookAt(const HomeOfSongs& from, bool mustAsk, Known known)
{
    using Next = SongsElsewhere::Next;
    Homes homes(disk, goOn, to, user, known);
    SongsElsewhere found;
    found.from = from;
    if (const auto [file, why] = homes.folderNames.markFile(); why != DiskResult::done) {
        found.notReadable.push_back({file, why, {}});
        return found;
    }
    const DiskResult read = homes.readNotes(from);
    found.from = homes.from;
    if (read != DiskResult::done) {
        found.notReadable.push_back({noteIn(to.folder), read, {}});
        return found;
    }
    found.isSettled = homes.hasNothingToBring();
    if (found.isSettled)
        return found;
    if (!homes.areSame) {
        found.notReadable.push_back({homes.from.folder, DiskResult::failed, {}});
        return found;
    }
    homes.lookHere();
    const FoundFiles there = homes.lookThere();
    if (homes.here.wasStopped || there.wasStopped)
        return found;
    Missing missing = homes.missingOf(there);
    found.notReadable = there.isThere ? missing.whyNotReadable() : homes.missingWithoutFolder();
    static_cast<void>(homes.takeOutStrangers(missing));
    found.files = namesOf(missing.files);
    found.asked = homes.listOf(missing, false);
    if (there.isThere)
        std::ranges::copy(homes.goneUnread(there), std::back_inserter(found.notReadable));
    if (!found.files.empty())
        found.givenUpUnread = homes.givenUpUnread();
    found.isForNewCopy = homes.isNew() &&
                         (!homes.here.isThere || isMissingOrEmpty(disk, to.at(songsInHome), to.isShippedTemplate));
    if (homes.wasAgreed() || (!found.files.empty() && found.isForNewCopy && !mustAsk))
        found.next = Next::bring;
    else if (!found.files.empty())
        found.next = Next::ask;
    else if (there.isThere && homes.hasNews(there, missing))
        found.next = Next::remember;
    found.isSettled = found.next == Next::nothing && found.notReadable.empty();
    return found;
}

BroughtOver BringOver::bring(const SongsElsewhere& found, Known known)
{
    return work(found.from, true, known, found.asked);
}

BroughtOver BringOver::bringAll(const HomeOfSongs& from, Known known)
{
    return work(from, true, known, {});
}

void BringOver::remember(const HomeOfSongs& from)
{
    static_cast<void>(work(from, false, Known::staysAway, {}));
}

bool BringOver::rememberWithoutUnread(const HomeOfSongs& from)
{
    return !work(from, false, Known::staysAway, {}, true).stoppedBy;
}

BroughtOver BringOver::work(const HomeOfSongs& from, bool isAgreed, Known known,
                            std::optional<FolderNote::Unfinished> asked, bool leavesUnread)
{
    BroughtOver end;
    end.from = from.folder;
    const DiskResult made = disk.makeFolder(user.places);
    std::unique_ptr<FolderLock> lock;
    DiskResult ready = disk.lock(user.places / "bringing", lock);
    if (isNothing(ready) && made != DiskResult::done)
        ready = made; // Such as a drive that is full.
    end.anotherIsAtIt = ready == DiskResult::inUse;
    Homes homes(disk, goOn, to, user, known);
    if (ready == DiskResult::done)
        ready = homes.folderNames.makeMark();
    if (ready == DiskResult::done)
        ready = homes.readNotes(from);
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
    homes.asked = std::move(asked);
    homes.lookHere();
    if (!homes.here.wasStopped)
        Copying(homes, isAgreed, leavesUnread, end).run();
    return end;
}

LeftThere BringOver::leaveThere(const SongsElsewhere& found)
{
    Homes homes(disk, goOn, to, user, Known::staysAway);
    DiskResult ready = homes.folderNames.makeMark();
    if (const DiskResult read = homes.readNotes(found.from); read != DiskResult::done)
        return {.files = {}, .notNoted = read};
    if (homes.hasNothingToBring())
        return {};
    if (!homes.areSame)
        return {.files = {}, .notNoted = DiskResult::failed};
    if (!homes.isWhatWasFound(found))
        return {};
    homes.lookHere();
    FoundFiles there = homes.lookThere();
    if (homes.here.wasStopped || there.wasStopped)
        return {.files = {}, .notNoted = DiskResult::failed};
    if (homes.noteThere.mark != found.asked.mark)
        there = {}; // The one that was shown is away, and this is another one.
    const Missing missing = homes.missingOf(there);
    const std::set<Checksum> told = found.contents();
    std::set<fs::path> left;
    for (const FoundFile& file : missing.files)
        if (told.contains(file.content))
            left.insert(homes.from.at(file.name));
    for (const NotBrought& each : there.isThere ? missing.whyNotReadable() : homes.missingWithoutFolder())
        if (!there.isThere || Homes::tells(found.notReadable, each.file))
            left.insert(each.file);
    static_cast<void>(disk.makeFolder(to.folder)); // If that fails, writing fails too.
    if (ready == DiskResult::done)
        ready = addToFolderNote(disk, to.folder, homes.refusal(there, missing, found));
    return {.files = {left.begin(), left.end()},
            .notNoted = ready == DiskResult::done ? std::nullopt : std::optional(ready)};
}

} // namespace iconsequence
