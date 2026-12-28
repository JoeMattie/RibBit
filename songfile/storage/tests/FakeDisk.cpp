#include "songfile/storage/tests/FakeDisk.h"

#include "songfile/storage/FileNames.h"
#include "songfile/storage/FolderWork.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <iterator>
#include <ranges>
#include <utility>

namespace iconsequence::test {

namespace {

namespace fs = std::filesystem;

bool isInside(const fs::path& path, const fs::path& folder)
{
    return std::mismatch(folder.begin(), folder.end(), path.begin(), path.end()).first == folder.end();
}

const fs::path& pathIn(const fs::path& path)
{
    return path;
}

template <typename File>
const fs::path& pathIn(const std::pair<const fs::path, File>& each)
{
    return each.first;
}

/// The folder itself and whatever is inside it, also further down. Paths are sorted by one name after the other, so
/// these are in one row.
template <typename Paths>
auto allInside(const Paths& paths, const fs::path& folder)
{
    const auto first = paths.lower_bound(folder);
    auto last = first;
    while (last != paths.end() && isInside(pathIn(*last), folder))
        ++last;
    return std::ranges::subrange(first, last);
}

bool isSameIgnoringCase(const fs::path& one, const fs::path& other)
{
    const auto isSame = [](const fs::path& left, const fs::path& right) {
        return withSmallLetters(textOf(left)) == withSmallLetters(textOf(right));
    };
    return std::equal(one.begin(), one.end(), other.begin(), other.end(), isSame);
}

/// The first folder below the root stands for a drive.
fs::path driveOf(const fs::path& path)
{
    const fs::path below = path.relative_path();
    return below.empty() ? path : path.root_path() / *below.begin();
}

bool needsSpace(const std::string& kind)
{
    return kind == "make file" || kind == "write" || kind == "flush" || kind == "append" || kind == "make folder";
}

/// Whether a call can leave something else on the drive. What it is called is "kind name of the file".
bool changesSomething(const std::string& call)
{
    const auto isIts = [&](const char* kind) { return call.starts_with(kind); };
    return std::ranges::any_of(std::array{"make ", "write ", "append ", "flush ", "set date ", "rename ", "remove ",
                                          "discard ", "lock "},
                               isIts);
}

} // namespace

class FakeLock final : public FolderLock {
public:
    FakeLock(FakeDisk& usedDisk, fs::path mine) : disk(usedDisk), path(std::move(mine)) { disk.locks.insert(path); }
    ~FakeLock() override { disk.locks.erase(path); }

private:
    FakeDisk& disk;
    fs::path path;
};

/// As on a Mac, it goes on leading to the same file when that is renamed or loses its name.
class FakeNewFile final : public NewFile {
public:
    FakeNewFile(FakeDisk& usedDisk, fs::path itsPath, int itsIdentity)
        : disk(usedDisk), path(std::move(itsPath)), identity(itsIdentity)
    {
    }

    DiskResult write(std::string_view bytes) override
    {
        const auto add = [this](std::string_view some) {
            if (const fs::path name = disk.nameOf(identity); !name.empty())
                disk.files[name].contents += some;
        };
        return disk.call(
            "write", path,
            [&] {
                add(bytes);
                return DiskResult::done;
            },
            [&] { add(bytes.substr(0, bytes.size() / 2)); });
    }

    DiskResult flush() override
    {
        return disk.call("flush", path, [] { return DiskResult::done; });
    }

    DiskResult readBack(Checksum& result, const GoOn& goOn) override
    {
        return disk.call("read back", path, [&] {
            const fs::path name = disk.nameOf(identity);
            result = checksumOf(name.empty() ? std::string() : disk.files[name].contents);
            if (goOn)
                static_cast<void>(goOn());
            return DiskResult::done;
        });
    }

    DiskResult discard() override
    {
        return disk.call("discard", path, [&] {
            const auto named = disk.files.find(path);
            if (named == disk.files.end())
                return DiskResult::missing;
            if (named->second.identity != identity)
                return DiskResult::notOurs;
            disk.files.erase(named);
            return DiskResult::done;
        });
    }

private:
    FakeDisk& disk;
    fs::path path;
    int identity;
};

void FakeDisk::stopAt(int call, Moment moment)
{
    stopCall = call;
    stopMoment = moment;
}

std::vector<std::pair<int, FakeDisk::Moment>> FakeDisk::stops() const
{
    std::vector<std::pair<int, Moment>> all;
    for (int number = 1; number <= callCount; ++number)
        if (changesSomething(call(number))) {
            all.emplace_back(number, Moment::before);
            const bool canRenameHalf = !drivesThatRenameInSteps.empty() && call(number).starts_with("rename ");
            if (call(number).starts_with("write ") || call(number).starts_with("append ") || canRenameHalf)
                all.emplace_back(number, Moment::during);
        }
    return all;
}

void FakeDisk::failFrom(int call, DiskResult result)
{
    failCall = call;
    failResult = result;
}

void FakeDisk::failOnly(int call, DiskResult result)
{
    onlyFailCall = call;
    failResult = result;
}

void FakeDisk::failEvery(const std::string& kind, const std::string& partOfName, DiskResult result)
{
    failing.push_back({kind, partOfName, result});
}

void FakeDisk::unreadableOnce(const std::string& partOfName, Unreadable which)
{
    unreadable.push_back({partOfName, which, true});
}

void FakeDisk::unreadableEverywhere(const std::string& partOfName, Unreadable which)
{
    unreadable.push_back({partOfName, which, false});
}

void FakeDisk::refuseLock(const fs::path& file, DiskResult result)
{
    lockRefusals[file] = result;
}

void FakeDisk::failComparisons()
{
    comparisonsFail = true;
}

bool FakeDisk::isUnreadable(const std::string& name, Unreadable which) const
{
    return std::ranges::any_of(unreadable, [&](const UnreadableName& each) {
        return each.which == which && name.find(each.partOfName) != std::string::npos;
    });
}

void FakeDisk::repair()
{
    failCall = onlyFailCall = 0;
    failing.clear();
    gone.clear();
    lockRefusals.clear();
    comparisonsFail = false;
}

void FakeDisk::restart()
{
    callCount = stopCall = 0;
    history.clear();
    isStopped = false;
}

void FakeDisk::takeOutOf(const fs::path& folder)
{
    for (const fs::path& path : filesIn(folder))
        filesOut.insert(files.extract(path));
    emptyPlaces.insert(folder);
}

void FakeDisk::putBackIn(const fs::path& folder)
{
    emptyPlaces.erase(folder);
    files.merge(filesOut);
    filesOut.clear();
}

void FakeDisk::put(const fs::path& path, std::string contents)
{
    files[path] = {std::move(contents), ++newestIdentity, ++time};
}

std::optional<std::string> FakeDisk::at(const fs::path& path) const
{
    const auto file = files.find(path);
    return file == files.end() ? std::nullopt : std::optional(file->second.contents);
}

std::vector<fs::path> FakeDisk::filesIn(const fs::path& folder) const
{
    std::vector<fs::path> found;
    for (const auto& [path, file] : allInside(files, folder))
        found.push_back(path);
    return found;
}

DiskResult FakeDisk::call(const std::string& kind, const fs::path& path, const std::function<DiskResult()>& work,
                          const Work& firstHalf)
{
    // What still runs while the app is being torn down must not touch the disk any more.
    if (isStopped)
        return DiskResult::failed;
    if (beforeCall)
        beforeCall(kind, path);
    ++callCount;
    history.push_back(kind + " " + textOf(path.filename()));
    const bool stops = callCount == stopCall;
    const auto stop = [this] {
        isStopped = true;
        throw Stopped{};
    };
    if (stops && stopMoment != Moment::after) {
        if (stopMoment == Moment::during && firstHalf && !failureOf(kind, path))
            firstHalf();
        stop();
    }
    if (callCount == failCall) {
        if (failResult == DiskResult::unreachable)
            gone.insert(driveOf(path));
        else if (failResult == DiskResult::full)
            for (const char* each : {"make file", "write", "flush", "append", "make folder"})
                failing.push_back({each, "", failResult});
        else
            failing.push_back({kind, textOf(path.filename()), failResult});
    }
    const auto failure = callCount == onlyFailCall ? std::optional(failResult) : failureOf(kind, path);
    const DiskResult result = failure ? *failure : work();
    if (result == DiskResult::done && needsSpace(kind) && files.contains(path))
        files[path].changed = ++time;
    if (stops)
        stop();
    if (afterCall)
        afterCall(kind, path);
    return result;
}

bool FakeDisk::leadsToMissingDrive(const fs::path& path) const
{
    const auto link = links.find(path);
    return link != links.end() && removedDrives.contains(driveOf(link->second));
}

std::optional<DiskResult> FakeDisk::failureOf(const std::string& kind, const fs::path& path) const
{
    const auto isOnIt = [&](const fs::path& drive) { return isInside(path, drive); };
    if (std::ranges::any_of(gone, isOnIt) || std::ranges::any_of(removedDrives, isOnIt))
        return DiskResult::unreachable;
    // The link itself is still there. As on a Mac, whoever follows it hears that nothing is there.
    const bool isAboutName = kind == "look" || kind == "make file" || kind == "rename" || kind == "remove";
    if (leadsToMissingDrive(path) && !isAboutName)
        return kind == "make folder" ? DiskResult::taken : DiskResult::missing;
    const auto isBehindIt = [&](const auto& each) {
        return path != each.first && isInside(path, each.first) && leadsToMissingDrive(each.first);
    };
    if (std::ranges::any_of(links, isBehindIt))
        return DiskResult::unreachable;
    if (kind == "make file" && emptyPlaces.contains(path.parent_path()))
        return DiskResult::notAllowed;
    if (textOf(path.filename()).size() > 255)
        return DiskResult::failed; // No drive takes a longer name.
    for (const Failing& each : failing)
        if ((each.kind.empty() || each.kind == kind) &&
            textOf(path.filename()).find(each.partOfName) != std::string::npos)
            return each.result;
    return std::nullopt;
}

bool FakeDisk::isReachable(const fs::path& folder) const
{
    return folders.contains(folder) && failureOf("look", folder) != DiskResult::unreachable;
}

std::string FakeDisk::numberOfDrive(const fs::path& folder)
{
    if (emptyPlaces.contains(driveOf(folder)))
        return "the computer's own";
    const auto number = driveNumbers.find(driveOf(folder));
    return number == driveNumbers.end() || !isReachable(folder) ? std::string() : number->second;
}

fs::path FakeDisk::nameOf(int identity) const
{
    const auto file = std::ranges::find_if(files, [&](const auto& each) { return each.second.identity == identity; });
    return file == files.end() ? fs::path() : file->first;
}

fs::path FakeDisk::there(const fs::path& asked) const
{
    const fs::path path = withoutSeparatorAtEnd(asked); // To a real disk, both ways to write a folder are the same.
    if (!drivesThatIgnoreCase.contains(driveOf(path)) || files.contains(path) || folders.contains(path))
        return path;
    const fs::path name = there(path.parent_path()) / path.filename();
    const auto isAsked = [&](const fs::path& other) { return isSameIgnoringCase(other, name); };
    if (const auto folder = std::ranges::find_if(folders, isAsked); folder != folders.end())
        return *folder;
    const auto file = std::ranges::find_if(files, [&](const auto& each) { return isAsked(each.first); });
    return file == files.end() ? name : file->first;
}

Found FakeDisk::look(const fs::path& asked)
{
    const fs::path path = there(asked);
    if (lookSaysNothing.contains(path))
        return Found::nothing;
    Found found = Found::unreachable;
    static_cast<void>(call("look", path, [&] {
        const auto link = links.find(path);
        const bool isLinkToNothing =
            link != links.end() && !files.contains(link->second) && !isReachable(link->second);
        if (folders.contains(path) && !leadsToMissingDrive(path))
            found = Found::folder;
        else if (isReachable(path.parent_path())) // As on a Mac, a link to nothing takes the name.
            found = files.contains(path) || isLinkToNothing ? Found::file : Found::nothing;
        return DiskResult::done;
    }));
    return found;
}

/// As on a real disk, only two files that are there can be compared.
std::optional<bool> FakeDisk::isSameFile(const fs::path& one, const fs::path& other)
{
    if (one == other)
        return true;
    const fs::path places[]{resolved(one), resolved(other)};
    const auto isThere = [&](const fs::path& path) {
        return isReachable(path.parent_path()) && (files.contains(path) || folders.contains(path));
    };
    if (comparisonsFail || !std::ranges::all_of(places, isThere))
        return std::nullopt;
    const auto isFile = [&](const fs::path& path) { return files.contains(path); };
    if (places[0] == places[1] || !std::ranges::all_of(places, isFile))
        return places[0] == places[1];
    const FakeFile& first = files.at(places[0]);
    const FakeFile& second = files.at(places[1]);
    return (keepsBothNames && first.identity == second.identity) ||
           (emptyFilesHaveOneNumber && first.contents.empty() && second.contents.empty());
}

DiskResult FakeDisk::read(const fs::path& asked, std::size_t mostBytes, std::string& contents)
{
    const fs::path path = there(asked);
    contents.clear();
    return call("read", path, [&] {
        if (!isReachable(path.parent_path()))
            return DiskResult::unreachable;
        if (!files.contains(path))
            return DiskResult::missing;
        contents = files[path].contents.substr(0, mostBytes + 1);
        bytesRead += contents.size();
        return contents.size() <= mostBytes ? DiskResult::done : DiskResult::tooBig;
    });
}

DiskResult FakeDisk::readPatiently(const fs::path& path, std::size_t mostBytes, std::string& contents)
{
    constexpr int mostTries = 3; // The real one has more, see Patience.
    for (int tries = 1;; ++tries) {
        const DiskResult result = read(path, mostBytes, contents);
        if ((result != DiskResult::inUse && result != DiskResult::notAllowed) || tries == mostTries)
            return result;
        if (whileWaiting)
            whileWaiting();
    }
}

DiskResult FakeDisk::checksum(const fs::path& path, Checksum& result)
{
    std::string contents;
    const DiskResult read = this->read(path, contents.max_size(), contents);
    result = checksumOf(contents);
    return read;
}

std::optional<std::uint64_t> FakeDisk::sizeOf(const fs::path& asked)
{
    const auto file = leadsToMissingDrive(asked) ? files.end() : files.find(there(asked));
    return file == files.end() ? std::nullopt : std::optional<std::uint64_t>(file->second.contents.size());
}

/// As on Windows, which has the same answer when a drive is out. A Mac says `missing`, and the tests with real files
/// look at that.
constexpr auto noSuchFolder = DiskResult::unreachable;

DiskResult FakeDisk::list(const fs::path& asked, std::vector<FileInFolder>& found)
{
    const fs::path folder = there(asked);
    found.clear();
    const DiskResult result = call("list", folder, [&] {
        if (!isReachable(folder))
            return noSuchFolder;
        for (const auto& [path, file] : allInside(files, folder)) {
            if (path.parent_path() != folder || leadsToMissingDrive(path))
                continue;
            const std::string name = textOf(path.filename());
            const bool isLink = links.contains(path) || notJudged.contains(path);
            if (isUnreadable(name, Unreadable::kind) || isUnreadable(name, Unreadable::time))
                found.push_back({name, std::nullopt, isLink});
            else
                found.push_back({name, fs::file_time_type(std::chrono::seconds(file.changed)), isLink});
        }
        for (const fs::path& other : allInside(folders, folder)) // Nobody can say that these are no files.
            if (const std::string name = textOf(other.filename());
                other.parent_path() == folder && other != folder && isUnreadable(name, Unreadable::kind))
                found.push_back({name, std::nullopt});
        return DiskResult::done;
    });
    std::erase_if(unreadable, [](const UnreadableName& each) { return each.once; });
    return result;
}

DiskResult FakeDisk::listFolders(const fs::path& asked, std::vector<std::string>& found)
{
    const fs::path folder = there(asked);
    found.clear();
    const DiskResult result = call("list folders", folder, [&] {
        if (!isReachable(folder))
            return noSuchFolder;
        for (const fs::path& other : allInside(folders, folder)) {
            if (other.parent_path() != folder || other == folder || leadsToMissingDrive(other))
                continue;
            found.push_back(textOf(other.filename()));
        }
        if (arrangeFolders)
            arrangeFolders(found);
        return DiskResult::done;
    });
    std::erase_if(unreadable, [](const UnreadableName& each) { return each.once; });
    return result;
}

DiskResult FakeDisk::listLinksToMissingDrives(const fs::path& asked, std::vector<std::string>& found)
{
    const fs::path folder = there(asked);
    found.clear();
    return call("list links", folder, [&] {
        if (!isReachable(folder))
            return noSuchFolder;
        for (const auto& each : links)
            if (each.first.parent_path() == folder && leadsToMissingDrive(each.first))
                found.push_back(textOf(each.first.filename()));
        return DiskResult::done;
    });
}

DiskResult FakeDisk::makeFile(const fs::path& asked, std::unique_ptr<NewFile>& file)
{
    const fs::path path = there(asked);
    return call("make file", path, [&] {
        if (!isReachable(path.parent_path()))
            return DiskResult::unreachable;
        if (files.contains(path) || folders.contains(path))
            return DiskResult::taken;
        put(path, "");
        file = std::make_unique<FakeNewFile>(*this, path, newestIdentity);
        return DiskResult::done;
    });
}

DiskResult FakeDisk::append(const fs::path& asked, std::string_view contents)
{
    const fs::path path = there(asked);
    return call(
        "append", path,
        [&] {
            if (!files.contains(path))
                return DiskResult::missing;
            files[path].contents += contents;
            return DiskResult::done;
        },
        [&] {
            if (files.contains(path))
                files[path].contents += contents.substr(0, contents.size() / 2);
        });
}

DiskResult FakeDisk::flush(const fs::path& asked)
{
    const fs::path path = there(asked);
    return call("flush", path, [&] { return files.contains(path) ? DiskResult::done : DiskResult::missing; });
}

DiskResult FakeDisk::setChanged(const fs::path& asked, fs::file_time_type changed)
{
    const fs::path path = there(asked);
    return call("set date", path, [&] {
        if (!files.contains(path))
            return DiskResult::missing;
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(changed.time_since_epoch());
        files[path].changed = static_cast<int>(seconds.count());
        return DiskResult::done;
    });
}

DiskResult FakeDisk::rename(const fs::path& askedFrom, const fs::path& askedTo)
{
    const fs::path from = there(askedFrom);
    const fs::path to = there(askedTo);
    return call("rename", to, [&] {
        if (!isReachable(from.parent_path()) || !isReachable(to.parent_path()))
            return DiskResult::unreachable;
        if (!files.contains(from) && !folders.contains(from))
            return DiskResult::missing;
        if (numberOfDrive(from.parent_path()) != numberOfDrive(to.parent_path()))
            return DiskResult::otherDrive;
        const bool isItself = from == to; // Only its capitals change.
        if (!isItself && (files.contains(to) || folders.contains(to)))
            return DiskResult::taken;
        const fs::path name = isItself ? to.parent_path() / askedTo.filename() : to;
        if (folders.contains(from)) {
            moveFolder(from, name);
            return DiskResult::done;
        }
        auto file = files.extract(from);
        file.key() = name;
        files.insert(std::move(file));
        return DiskResult::done;
    }, [&] {
        const auto file = files.find(from);
        if (!drivesThatRenameInSteps.contains(from.parent_path()) || files.contains(to) || file == files.end())
            return;
        if (keepsBothNames)
            files.emplace(to, FakeFile(file->second));
        else
            files.erase(file);
    });
}

void FakeDisk::giveDataToOneName(bool toTheFirst)
{
    for (auto one = files.begin(); one != files.end(); ++one)
        for (auto other = std::next(one); other != files.end(); ++other)
            if (one->second.identity == other->second.identity)
                (toTheFirst ? other : one)->second = {"", ++newestIdentity, ++time};
}

void FakeDisk::deleteFile(const fs::path& path)
{
    const auto file = files.extract(path);
    for (auto& [other, left] : files)
        if (keepsBothNames && left.identity == file.mapped().identity)
            left.contents = "something else was written over this";
}

void FakeDisk::moveFolder(const fs::path& from, const fs::path& to)
{
    const auto moved = [&](const fs::path& path) { return path == from ? to : to / path.lexically_relative(from); };
    std::vector<fs::path> inside;
    std::ranges::copy(allInside(folders, from), std::back_inserter(inside));
    for (const fs::path& folder : inside) {
        folders.erase(folder);
        folders.insert(moved(folder));
    }
    for (const fs::path& path : filesIn(from)) {
        auto file = files.extract(path);
        file.key() = moved(path);
        files.insert(std::move(file));
    }
}

DiskResult FakeDisk::remove(const fs::path& path)
{
    return call("remove", path, [&] {
        if (!isReachable(path.parent_path()))
            return DiskResult::unreachable;
        if (!files.contains(path))
            return DiskResult::missing;
        deleteFile(path);
        return DiskResult::done;
    });
}

DiskResult FakeDisk::removeOurs(const fs::path& asked, const Checksum& content)
{
    const fs::path path = there(asked);
    return call("remove", path, [&] {
        if (!isReachable(path.parent_path()))
            return DiskResult::unreachable;
        if (!files.contains(path))
            return DiskResult::missing;
        if (checksumOf(files[path].contents) != content)
            return DiskResult::notOurs;
        deleteFile(path);
        return DiskResult::done;
    });
}

DiskResult FakeDisk::makeFolder(const fs::path& asked)
{
    const fs::path folder = there(asked);
    return call("make folder", folder, [&] {
        for (fs::path path = folder; path != path.root_path(); path = path.parent_path())
            if (files.contains(path))
                return DiskResult::unreachable;
            else if (const auto link = links.find(path); link != links.end() && !folders.contains(path) &&
                                                         !folders.contains(link->second))
                return DiskResult::taken; // The link leads to nothing.
        for (fs::path path = folder; path != path.root_path(); path = path.parent_path())
            folders.insert(path);
        folders.insert(folder.root_path());
        return DiskResult::done;
    });
}

DiskResult FakeDisk::removeEmptyFolder(const fs::path& folder)
{
    return call("remove folder", folder, [&] {
        if (!folders.contains(folder))
            return DiskResult::missing;
        if (!filesIn(folder).empty() || std::ranges::distance(allInside(folders, folder)) > 1)
            return DiskResult::taken;
        folders.erase(folder);
        return DiskResult::done;
    });
}

DiskResult FakeDisk::lock(const fs::path& file, std::unique_ptr<FolderLock>& lock)
{
    lock.reset();
    return call("lock", file, [&] {
        if (const auto refused = lockRefusals.find(file); refused != lockRefusals.end())
            return refused->second;
        if (!isReachable(file.parent_path()))
            return DiskResult::unreachable;
        if (locks.contains(file))
            return DiskResult::inUse;
        if (!files.contains(file))
            put(file, "");
        lock = std::make_unique<FakeLock>(*this, file);
        return DiskResult::done;
    });
}

} // namespace iconsequence::test
