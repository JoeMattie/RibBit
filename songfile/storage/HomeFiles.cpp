#include "songfile/storage/HomeFiles.h"

#include "songfile/format/FileKind.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view parts[]{songsInHome, soundsInHome};

bool isOfKind(const FileKind& kind, const std::string& name)
{
    const std::string folder = folderOfName(name);
    return isNamedLike(kind, std::string_view(name).substr(folder.empty() ? 0 : folder.size() + 1));
}

/// A link leads to songs that belong to another place. But what nobody can look at just now counts as a link, too, and
/// can be a folder with songs. False when that is so.
bool isCertainlyLink(Disk& disk, const fs::path& path)
{
    return disk.resolved(path) != disk.resolved(path.parent_path()) / path.filename();
}

} // namespace

bool isSong(const FileInFolder& file)
{
    return isOfKind(songFile, file.name);
}

bool isSongOrSound(const FileInFolder& file)
{
    return isSong(file) || isOfKind(soundFile, file.name);
}

std::string_view partOf(const FileInFolder& file)
{
    const std::string name = withSmallLetters(file.name);
    const auto isInside = [&](std::string_view part) { return name.starts_with(withSmallLetters(part) + "/"); };
    const auto* const part = std::ranges::find_if(parts, isInside);
    return part == std::end(parts) ? std::string_view() : *part;
}

bool isNewer(const FileInFolder& one, const FileInFolder& other)
{
    return one.changed > other.changed;
}

bool isIn(const fs::path& folder, const fs::path& file)
{
    return std::mismatch(folder.begin(), folder.end(), file.begin(), file.end()).first == folder.end();
}

FilesInHome filesIn(Disk& disk, const HomeOfSongs& home, const std::string& folder, bool alsoInside)
{
    FilesInHome all;
    std::vector<std::string> open{folder};
    while (!open.empty()) {
        const std::string name = std::move(open.back());
        open.pop_back();
        const std::string before = name.empty() ? "" : name + "/";
        std::vector<FileInFolder> files;
        std::vector<std::string> folders;
        const bool isListed = disk.list(home.at(name), files) == DiskResult::done &&
                              (!alsoInside || disk.listFolders(home.at(name), folders) == DiskResult::done);
        all.isComplete = all.isComplete && (isListed || isDeleted(disk, home.at(name)));
        for (const FileInFolder& file : files)
            all.files.push_back({before + file.name, file.changed});
        for (const std::string& each : folders)
            if (const fs::path inside = home.at(before + each); !disk.isLink(inside))
                open.push_back(before + each);
            else
                all.isComplete = all.isComplete && isCertainlyLink(disk, inside);
    }
    return all;
}

FilesInHome songsBelow(Disk& disk, const HomeOfSongs& home)
{
    FilesInHome all = filesIn(disk, home, "", true);
    std::erase_if(all.files, std::not_fn(isSongOrSound));
    return all;
}

std::vector<FileInFolder> songsAt(Disk& disk, const HomeOfSongs& home)
{
    return allSongsAt(disk, home).files;
}

FilesInHome allSongsAt(Disk& disk, const HomeOfSongs& home)
{
    FilesInHome all;
    const auto add = [&](const std::string& folder, bool alsoInside) {
        FilesInHome found = filesIn(disk, home, folder, alsoInside);
        std::ranges::move(found.files, std::back_inserter(all.files));
        all.isComplete = all.isComplete && found.isComplete;
    };
    for (const std::string_view part : parts)
        if (!disk.isLink(home.at(part)))
            add(std::string(part), true);
        else
            all.isComplete = all.isComplete && isCertainlyLink(disk, home.at(part));
    FolderNote note;
    const DiskResult read = readFolderNote(disk, home.folder, note);
    all.isComplete = all.isComplete && (read == DiskResult::done || read == DiskResult::missing);
    for (const std::string& each : note.otherFolders)
        add(each, false);
    std::erase_if(all.files, std::not_fn(isSongOrSound));
    std::ranges::sort(all.files, isNewer);
    return all;
}

bool areEqual(Disk& disk, const fs::path& one, const fs::path& other)
{
    Checksum first;
    Checksum second;
    return disk.checksum(one, first) == DiskResult::done && disk.checksum(other, second) == DiskResult::done &&
           first == second;
}

SongsByContent::SongsByContent(Disk& usedDisk, const HomeOfSongs& itsHome, const std::vector<FileInFolder>& songs)
    : disk(usedDisk), home(itsHome)
{
    for (const FileInFolder& song : songs) {
        const auto size = disk.sizeOf(home.at(song.name));
        size ? static_cast<void>(names.emplace(*size, song.name)) : static_cast<void>(knowsAllSizes = false);
    }
}

SongsByContent::Found SongsByContent::find(const Checksum& content) const
{
    Found found{.name = {}, .isInCloud = false, .isCertain = knowsAllSizes};
    const auto [first, last] = names.equal_range(content.size);
    for (auto each = first; each != last; ++each) {
        const fs::path file = home.at(each->second);
        if (disk.isOnlyInCloud(file)) {
            found.isInCloud = true;
            continue;
        }
        Checksum there;
        const DiskResult read = disk.checksum(file, there);
        if (read == DiskResult::done && there == content)
            return {.name = each->second, .isInCloud = false, .isCertain = true};
        found.isCertain = found.isCertain && (read == DiskResult::done || isFileDeleted(disk, file));
    }
    return found;
}

SongsByContent::Found SongsByContent::findEqual(const fs::path& file) const
{
    const auto size = disk.sizeOf(file);
    if (size && knowsAllSizes && !names.contains(*size))
        return {};
    Checksum content;
    const bool isRead = disk.checksum(file, content) == DiskResult::done;
    return isRead ? find(content) : Found{.name = {}, .isInCloud = false, .isCertain = false};
}

std::optional<bool> SongsByContent::canHave(const Checksum& content) const
{
    const Found found = find(content);
    return found.isCertain ? std::optional(!found.name.empty() || found.isInCloud) : std::nullopt;
}

} // namespace iconsequence
