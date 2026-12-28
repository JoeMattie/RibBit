#include "songfile/storage/tests/WatchedDisk.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <map>
#include <mutex>
#include <thread>
#include <utility>

namespace iconsequence::test {

namespace fs = std::filesystem;

using Clock = std::chrono::steady_clock;

namespace {

double secondsSince(Clock::time_point time)
{
    return std::chrono::duration<double>(Clock::now() - time).count();
}

} // namespace

/// The calls that are under way, on all threads. A thread of its own writes them when a test takes too long.
class Calls {
public:
    Calls() : writer([this] { writeWhenLate(); }) {}
    ~Calls()
    {
        {
            const std::lock_guard guard(mutex);
            isOver = true;
        }
        over.notify_one();
        writer.join();
    }
    Calls(const Calls&) = delete;
    Calls& operator=(const Calls&) = delete;

    int begin(std::string text)
    {
        const std::lock_guard guard(mutex);
        underWay[++made] = {std::move(text), Clock::now()};
        return made;
    }
    void end(int number)
    {
        const std::lock_guard guard(mutex);
        underWay.erase(number);
    }

private:
    struct Started {
        std::string text;
        Clock::time_point start;
    };

    void writeWhenLate()
    {
        std::unique_lock lock(mutex);
        auto next = start + std::chrono::seconds(15);
        while (!over.wait_until(lock, next, [this] { return isOver; })) {
            write();
            next += std::chrono::seconds(5);
        }
    }
    void write() const
    {
        std::fprintf(stderr, "\n  after %.0f s and %d calls to the disk:", secondsSince(start), made);
        for (const auto& each : underWay)
            std::fprintf(stderr, " %s (for %.1f s)", each.second.text.c_str(), secondsSince(each.second.start));
        std::fputs(underWay.empty() ? " none is under way" : "", stderr);
        std::fflush(stderr);
    }

    const Clock::time_point start = Clock::now();
    std::mutex mutex;
    std::condition_variable over;
    bool isOver = false;
    int made = 0;
    std::map<int, Started> underWay;
    std::thread writer; // The last one, because it uses the others.
};

namespace {

/// Is under way until the end of the statement that makes it.
class Call {
public:
    Call(Calls& allCalls, const char* what, const fs::path& path)
        : calls(allCalls), number(calls.begin(what + (" " + textOf(path.filename()))))
    {
    }
    ~Call() { calls.end(number); }
    Call(const Call&) = delete;
    Call& operator=(const Call&) = delete;

    Disk* operator->() const { return &realDisk(); }

private:
    Calls& calls;
    const int number;
};

class WatchedFile final : public NewFile {
public:
    WatchedFile(Calls& allCalls, fs::path itsPath, std::unique_ptr<NewFile> realFile)
        : calls(allCalls), path(std::move(itsPath)), file(std::move(realFile))
    {
    }

    DiskResult write(std::string_view bytes) override
    {
        const Call call(calls, "write", path);
        return file->write(bytes);
    }
    DiskResult flush() override
    {
        const Call call(calls, "flush", path);
        return file->flush();
    }
    DiskResult readBack(Checksum& result, const GoOn& goOn) override
    {
        const Call call(calls, "read back", path);
        return file->readBack(result, goOn);
    }
    DiskResult discard() override
    {
        const Call call(calls, "discard", path);
        return file->discard();
    }

private:
    Calls& calls;
    const fs::path path;
    const std::unique_ptr<NewFile> file;
};

} // namespace

WatchedDisk::WatchedDisk() : calls(std::make_unique<Calls>()) {}

WatchedDisk::~WatchedDisk() = default;

fs::path WatchedDisk::resolved(const fs::path& path)
{
    return Call(*calls, "resolve", path)->resolved(path);
}

Found WatchedDisk::look(const fs::path& path)
{
    return Call(*calls, "look at", path)->look(path);
}

bool WatchedDisk::canChange(const fs::path& path)
{
    return Call(*calls, "can change", path)->canChange(path);
}

DiskResult WatchedDisk::read(const fs::path& path, std::size_t mostBytes, std::string& contents)
{
    return Call(*calls, "read", path)->read(path, mostBytes, contents);
}

DiskResult WatchedDisk::checksum(const fs::path& path, Checksum& result)
{
    return Call(*calls, "check", path)->checksum(path, result);
}

std::optional<std::uint64_t> WatchedDisk::sizeOf(const fs::path& path)
{
    return Call(*calls, "get the size of", path)->sizeOf(path);
}

DiskResult WatchedDisk::list(const fs::path& folder, std::vector<FileInFolder>& files)
{
    return Call(*calls, "list", folder)->list(folder, files);
}

DiskResult WatchedDisk::listFolders(const fs::path& folder, std::vector<std::string>& names)
{
    return Call(*calls, "list folders in", folder)->listFolders(folder, names);
}

DiskResult WatchedDisk::listLinksToMissingDrives(const fs::path& folder, std::vector<std::string>& names)
{
    return Call(*calls, "list links in", folder)->listLinksToMissingDrives(folder, names);
}

std::string WatchedDisk::numberOfDrive(const fs::path& folder)
{
    return Call(*calls, "number of drive of", folder)->numberOfDrive(folder);
}

bool WatchedDisk::canRenameSafely(const fs::path& folder)
{
    return Call(*calls, "can rename in", folder)->canRenameSafely(folder);
}

bool WatchedDisk::canSaveSafely(const fs::path& folder)
{
    return Call(*calls, "can save in", folder)->canSaveSafely(folder);
}

std::optional<std::uint64_t> WatchedDisk::freeSpace(const fs::path& folder)
{
    return Call(*calls, "free space of", folder)->freeSpace(folder);
}

std::optional<bool> WatchedDisk::isSameFile(const fs::path& one, const fs::path& other)
{
    return Call(*calls, "compare", one)->isSameFile(one, other);
}

bool WatchedDisk::isLink(const fs::path& path)
{
    return Call(*calls, "is link", path)->isLink(path);
}

DiskResult WatchedDisk::makeFile(const fs::path& path, std::unique_ptr<NewFile>& file)
{
    const DiskResult result = Call(*calls, "make", path)->makeFile(path, file);
    if (file)
        file = std::make_unique<WatchedFile>(*calls, path, std::move(file));
    return result;
}

DiskResult WatchedDisk::append(const fs::path& path, std::string_view contents)
{
    return Call(*calls, "append to", path)->append(path, contents);
}

DiskResult WatchedDisk::flush(const fs::path& path)
{
    return Call(*calls, "flush", path)->flush(path);
}

DiskResult WatchedDisk::setChanged(const fs::path& path, fs::file_time_type time)
{
    return Call(*calls, "set the date of", path)->setChanged(path, time);
}

DiskResult WatchedDisk::rename(const fs::path& from, const fs::path& to)
{
    if (beforeRename)
        beforeRename();
    return Call(*calls, "rename", from)->rename(from, to);
}

DiskResult WatchedDisk::remove(const fs::path& path)
{
    return Call(*calls, "remove", path)->remove(path);
}

DiskResult WatchedDisk::removeOurs(const fs::path& path, const Checksum& content)
{
    return Call(*calls, "remove ours", path)->removeOurs(path, content);
}

DiskResult WatchedDisk::makeFolder(const fs::path& folder)
{
    return Call(*calls, "make folder", folder)->makeFolder(folder);
}

DiskResult WatchedDisk::removeEmptyFolder(const fs::path& folder)
{
    return Call(*calls, "remove folder", folder)->removeEmptyFolder(folder);
}

DiskResult WatchedDisk::lock(const fs::path& file, std::unique_ptr<FolderLock>& lock)
{
    return Call(*calls, "lock", file)->lock(file, lock);
}

} // namespace iconsequence::test
