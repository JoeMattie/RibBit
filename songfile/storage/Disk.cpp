#include "songfile/storage/Disk.h"

#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <charconv>
#include <system_error>

namespace iconsequence {

// This is FNV-1a with 64 bits.
void Checksum::add(std::string_view bytes)
{
    size += bytes.size();
    for (const char byte : bytes) {
        hash ^= static_cast<unsigned char>(byte);
        hash *= 1'099'511'628'211U;
    }
}

std::string Checksum::toText() const
{
    constexpr std::string_view digits = "0123456789abcdef";
    std::string text = std::to_string(size) + "-";
    for (int shift = 60; shift >= 0; shift -= 4)
        text += digits[(hash >> shift) & 0xfU];
    return text;
}

std::optional<Checksum> Checksum::fromText(std::string_view text)
{
    const std::size_t dash = text.find('-');
    if (dash == std::string_view::npos)
        return std::nullopt;
    Checksum result{.size = 0, .hash = 0};
    const char* const end = text.data() + text.size();
    const auto size = std::from_chars(text.data(), text.data() + dash, result.size);
    const auto hash = std::from_chars(text.data() + dash + 1, end, result.hash, 16);
    // Only a text that toText() could have written counts, so that half of one never does.
    return size.ec == std::errc{} && hash.ec == std::errc{} && result.toText() == text ? std::optional(result)
                                                                                        : std::nullopt;
}

Checksum checksumOf(std::string_view bytes)
{
    Checksum result;
    result.add(bytes);
    return result;
}

// For disks in tests. The real ones do it in one go.
DiskResult Disk::browse(const std::filesystem::path& folder, const std::function<bool(std::string_view)>& isWanted,
                        const GoOn& goOn, std::vector<NameToShow>& found)
{
    found.clear();
    std::vector<std::string> folders;
    std::vector<FileInFolder> files;
    DiskResult result = listFolders(folder, folders);
    if (result == DiskResult::done && (!goOn || goOn()))
        result = list(folder, files);
    if (result != DiskResult::done)
        return result;
    std::erase_if(files, [&](const FileInFolder& file) { return !isWanted(file.name); });
    for (std::string& name : folders) // A name that nobody can judge is in both lists.
        if (std::ranges::none_of(files, [&](const FileInFolder& file) { return !file.changed && file.name == name; }))
            found.push_back({.name = std::move(name), .isFolder = true});
    for (FileInFolder& file : files)
        found.push_back({std::move(file.name), false, file.changed, file.isLink});
    return result;
}

bool isDeleted(Disk& disk, std::filesystem::path folder)
{
    Found found = disk.look(folder);
    while (found == Found::unreachable && folder.has_relative_path()) {
        folder = folder.parent_path();
        found = disk.look(folder);
    }
    return found == Found::nothing || (found == Found::file && !disk.isLink(folder));
}

bool isFileDeleted(Disk& disk, const std::filesystem::path& file)
{
    const Found found = disk.look(file);
    return found == Found::nothing || (found == Found::unreachable && isDeleted(disk, file.parent_path()));
}

std::string numberOfDriveAround(Disk& disk, std::filesystem::path folder)
{
    while (disk.look(folder) != Found::folder && folder != folder.parent_path())
        folder = folder.parent_path();
    return disk.numberOfDrive(folder);
}

bool isMadeBySystem(const FileInFolder& file)
{
    const std::string name = withSmallLetters(file.name);
    return name == ".ds_store" || name == "desktop.ini" || name == "thumbs.db";
}

bool isMissingOrEmpty(Disk& disk, const std::filesystem::path& folder, IgnoreFile ignore)
{
    std::vector<FileInFolder> files;
    std::vector<std::string> folders;
    std::vector<std::string> links;
    const auto ignored = [&](const FileInFolder& file) {
        return isMadeBySystem(file) || (ignore != nullptr && ignore(disk, folder, file));
    };
    return isFileDeleted(disk, folder) || // Also when the folder around it is not there yet.
           (disk.list(folder, files) == DiskResult::done && std::ranges::all_of(files, ignored) &&
            disk.listFolders(folder, folders) == DiskResult::done && folders.empty() &&
            disk.listLinksToMissingDrives(folder, links) == DiskResult::done && links.empty());
}

DiskResult writeNewFile(Disk& disk, const std::filesystem::path& path, std::string_view contents)
{
    std::unique_ptr<NewFile> file;
    if (const DiskResult made = disk.makeFile(path, file); made != DiskResult::done)
        return made;
    Checksum onDisk;
    DiskResult result = file->write(contents);
    if (result == DiskResult::done)
        result = file->flush();
    if (result == DiskResult::done)
        result = file->readBack(onDisk, {});
    if (result == DiskResult::done && onDisk != checksumOf(contents))
        result = DiskResult::failed;
    if (result != DiskResult::done)
        static_cast<void>(file->discard());
    return result;
}

std::string textOf(const std::filesystem::path& path)
{
    try {
        const std::u8string text = path.u8string();
        return {text.begin(), text.end()};
    } catch (const std::system_error&) {
        return {}; // Windows allows names that are no text.
    }
}

std::filesystem::path pathOf(std::string_view text)
{
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

} // namespace iconsequence
