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
            if (!disk.isLink(home.at(before + each)))
                open.push_back(before + each);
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
    std::vector<FileInFolder> songs;
    for (const std::string_view part : parts)
        if (!disk.isLink(home.at(part)))
            std::ranges::move(filesIn(disk, home, std::string(part), true).files, std::back_inserter(songs));
    FolderNote note;
    static_cast<void>(readFolderNote(disk, home.folder, note));
    for (const std::string& each : note.otherFolders)
        std::ranges::move(filesIn(disk, home, each, false).files, std::back_inserter(songs));
    std::erase_if(songs, std::not_fn(isSongOrSound));
    std::ranges::sort(songs, isNewer);
    return songs;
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
    for (const FileInFolder& song : songs)
        if (const auto size = disk.sizeOf(home.at(song.name)))
            names.emplace(*size, song.name);
}

std::string SongsByContent::nameOf(const Checksum& content) const
{
    const auto [first, last] = names.equal_range(content.size);
    const auto isIt = [&](const auto& each) {
        const fs::path file = home.at(each.second);
        Checksum there;
        return !disk.isOnlyInCloud(file) && disk.checksum(file, there) == DiskResult::done && there == content;
    };
    const auto found = std::find_if(first, last, isIt);
    return found == last ? std::string() : found->second;
}

bool SongsByContent::canHave(const Checksum& content) const
{
    const auto [first, last] = names.equal_range(content.size);
    const auto isInCloud = [&](const auto& each) { return disk.isOnlyInCloud(home.at(each.second)); };
    return std::any_of(first, last, isInCloud) || !nameOf(content).empty();
}

std::string SongsByContent::nameOfEqual(const fs::path& file) const
{
    const auto size = disk.sizeOf(file);
    Checksum content;
    if (!size || !names.contains(*size) || disk.checksum(file, content) != DiskResult::done)
        return {};
    return nameOf(content);
}

} // namespace iconsequence
