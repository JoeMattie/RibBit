#include "songfile/storage/tests/FakeDisk.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace iconsequence::test {

namespace {

namespace fs = std::filesystem;

bool isInside(const fs::path& path, const fs::path& folder)
{
    return std::mismatch(folder.begin(), folder.end(), path.begin(), path.end()).first == folder.end();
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

void FakeDisk::failFrom(int call, DiskResult result)
{
    failCall = call;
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
    failCall = 0;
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
    for (const auto& [path, file] : files)
        if (isInside(path, folder))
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
    const auto failure = failureOf(kind, path);
    const DiskResult result = failure ? *failure : work();
    if (result == DiskResult::done && (needsSpace(kind) || kind == "rename") && files.contains(path))
        files[path].changed = ++time;
    if (stops)
        stop();
    return result;
}

std::optional<DiskResult> FakeDisk::failureOf(const std::string& kind, const fs::path& path) const
{
    const auto isOnIt = [&](const fs::path& drive) { return isInside(path, drive); };
    if (std::ranges::any_of(gone, isOnIt) || std::ranges::any_of(removedDrives, isOnIt))
        return DiskResult::unreachable;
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

fs::path FakeDisk::nameOf(int identity) const
{
    const auto file = std::ranges::find_if(files, [&](const auto& each) { return each.second.identity == identity; });
    return file == files.end() ? fs::path() : file->first;
}

Found FakeDisk::look(const fs::path& path)
{
    Found found = Found::unreachable;
    static_cast<void>(call("look", path, [&] {
        if (folders.contains(path))
            found = Found::folder;
        else if (isReachable(path.parent_path()))
            found = files.contains(path) ? Found::file : Found::nothing;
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
    return places[0] == places[1];
}

DiskResult FakeDisk::read(const fs::path& path, std::size_t mostBytes, std::string& contents)
{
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

DiskResult FakeDisk::checksum(const fs::path& path, Checksum& result)
{
    std::string contents;
    const DiskResult read = this->read(path, contents.max_size(), contents);
    result = checksumOf(contents);
    return read;
}

DiskResult FakeDisk::list(const fs::path& folder, std::vector<FileInFolder>& found)
{
    found.clear();
    const DiskResult result = call("list", folder, [&] {
        if (!isReachable(folder))
            return isReachable(folder.parent_path()) ? DiskResult::missing : DiskResult::unreachable;
        for (const auto& [path, file] : files) {
            if (path.parent_path() != folder)
                continue;
            const std::string name = textOf(path.filename());
            if (isUnreadable(name, Unreadable::kind) || isUnreadable(name, Unreadable::time))
                found.push_back({name, std::nullopt});
            else
                found.push_back({name, fs::file_time_type(std::chrono::seconds(file.changed))});
        }
        return DiskResult::done;
    });
    std::erase_if(unreadable, [](const UnreadableName& each) { return each.once; });
    return result;
}

DiskResult FakeDisk::listFolders(const fs::path& folder, std::vector<std::string>& found)
{
    found.clear();
    const DiskResult result = call("list folders", folder, [&] {
        if (!isReachable(folder))
            return isReachable(folder.parent_path()) ? DiskResult::missing : DiskResult::unreachable;
        for (const fs::path& other : folders) {
            if (other.parent_path() != folder || other == folder)
                continue;
            found.push_back(textOf(other.filename()));
        }
        return DiskResult::done;
    });
    std::erase_if(unreadable, [](const UnreadableName& each) { return each.once; });
    return result;
}

DiskResult FakeDisk::makeFile(const fs::path& path, std::unique_ptr<NewFile>& file)
{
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

DiskResult FakeDisk::append(const fs::path& path, std::string_view contents)
{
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

DiskResult FakeDisk::flush(const fs::path& path)
{
    return call("flush", path, [&] { return files.contains(path) ? DiskResult::done : DiskResult::missing; });
}

DiskResult FakeDisk::rename(const fs::path& from, const fs::path& to)
{
    return call("rename", to, [&] {
        if (!isReachable(from.parent_path()) || !isReachable(to.parent_path()))
            return DiskResult::unreachable;
        if (!files.contains(from))
            return DiskResult::missing;
        if (files.contains(to) || folders.contains(to))
            return DiskResult::taken;
        auto file = files.extract(from);
        file.key() = to;
        files.insert(std::move(file));
        return DiskResult::done;
    });
}

DiskResult FakeDisk::remove(const fs::path& path)
{
    return call("remove", path, [&] {
        if (!isReachable(path.parent_path()))
            return DiskResult::unreachable;
        return files.erase(path) > 0 ? DiskResult::done : DiskResult::missing;
    });
}

DiskResult FakeDisk::removeOurs(const fs::path& path, const Checksum& content)
{
    return call("remove", path, [&] {
        if (!isReachable(path.parent_path()))
            return DiskResult::unreachable;
        if (!files.contains(path))
            return DiskResult::missing;
        if (checksumOf(files[path].contents) != content)
            return DiskResult::notOurs;
        files.erase(path);
        return DiskResult::done;
    });
}

DiskResult FakeDisk::makeFolder(const fs::path& folder)
{
    return call("make folder", folder, [&] {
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
        const auto isIn = [&](const fs::path& path) { return path != folder && isInside(path, folder); };
        if (!filesIn(folder).empty() || std::ranges::any_of(folders, isIn))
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
        if (!isReachable(file.parent_path()) || locks.contains(file))
            return DiskResult::inUse;
        if (!files.contains(file))
            put(file, "");
        lock = std::make_unique<FakeLock>(*this, file);
        return DiskResult::done;
    });
}

} // namespace iconsequence::test
