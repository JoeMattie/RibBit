#include "songfile/storage/tests/WatchedDisk.h"

#include <cstdio>

namespace iconsequence::test {

namespace fs = std::filesystem;

Disk& WatchedDisk::realDiskFor(const char* call, const fs::path& path)
{
    constexpr std::chrono::seconds shouldBeOver{15};
    constexpr int mostWritten = 100;
    const std::chrono::duration<double> time = std::chrono::steady_clock::now() - start;
    if (time > shouldBeOver && written++ < mostWritten) {
        std::fprintf(stderr, "\n  after %.1f s: %s %s", time.count(), call, textOf(path.filename()).c_str());
        std::fflush(stderr);
    }
    return realDisk();
}

fs::path WatchedDisk::resolved(const fs::path& path)
{
    return realDiskFor("resolve", path).resolved(path);
}

Found WatchedDisk::look(const fs::path& path)
{
    return realDiskFor("look at", path).look(path);
}

bool WatchedDisk::canChange(const fs::path& path)
{
    return realDiskFor("can change", path).canChange(path);
}

DiskResult WatchedDisk::read(const fs::path& path, std::size_t mostBytes, std::string& contents)
{
    return realDiskFor("read", path).read(path, mostBytes, contents);
}

DiskResult WatchedDisk::checksum(const fs::path& path, Checksum& result)
{
    return realDiskFor("check", path).checksum(path, result);
}

DiskResult WatchedDisk::list(const fs::path& folder, std::vector<FileInFolder>& files)
{
    return realDiskFor("list", folder).list(folder, files);
}

DiskResult WatchedDisk::listFolders(const fs::path& folder, std::vector<std::string>& names)
{
    return realDiskFor("list folders in", folder).listFolders(folder, names);
}

bool WatchedDisk::canRenameSafely(const fs::path& folder)
{
    return realDiskFor("can rename in", folder).canRenameSafely(folder);
}

std::optional<std::uint64_t> WatchedDisk::freeSpace(const fs::path& folder)
{
    return realDiskFor("free space of", folder).freeSpace(folder);
}

bool WatchedDisk::isSameFile(const fs::path& one, const fs::path& other)
{
    return realDiskFor("compare", one).isSameFile(one, other);
}

bool WatchedDisk::isLink(const fs::path& path)
{
    return realDiskFor("is link", path).isLink(path);
}

DiskResult WatchedDisk::makeFile(const fs::path& path, std::unique_ptr<NewFile>& file)
{
    return realDiskFor("make", path).makeFile(path, file);
}

DiskResult WatchedDisk::append(const fs::path& path, std::string_view contents)
{
    return realDiskFor("append to", path).append(path, contents);
}

DiskResult WatchedDisk::flush(const fs::path& path)
{
    return realDiskFor("flush", path).flush(path);
}

DiskResult WatchedDisk::rename(const fs::path& from, const fs::path& to)
{
    return realDiskFor("rename", from).rename(from, to);
}

DiskResult WatchedDisk::remove(const fs::path& path)
{
    return realDiskFor("remove", path).remove(path);
}

DiskResult WatchedDisk::removeOurs(const fs::path& path, const Checksum& content)
{
    return realDiskFor("remove ours", path).removeOurs(path, content);
}

DiskResult WatchedDisk::makeFolder(const fs::path& folder)
{
    return realDiskFor("make folder", folder).makeFolder(folder);
}

DiskResult WatchedDisk::removeEmptyFolder(const fs::path& folder)
{
    return realDiskFor("remove folder", folder).removeEmptyFolder(folder);
}

std::unique_ptr<FolderLock> WatchedDisk::lock(const fs::path& file)
{
    return realDiskFor("lock", file).lock(file);
}

} // namespace iconsequence::test
