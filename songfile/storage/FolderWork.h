#pragma once

#include "songfile/storage/Disk.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence {

// What a Disk does in the same way on every system. Only the numbers of the system's errors differ.

using ResultOfError = DiskResult (*)(int error);

std::filesystem::path withLinksFollowed(const std::filesystem::path& path);
std::optional<bool> leadToSameFile(const std::filesystem::path& one, const std::filesystem::path& other);
/// Whether the name leads to another file than the handle: sameFile and markedAsLink are empty when unknown.
bool nameIsAnotherFile(std::optional<bool> sameFile, std::optional<bool> markedAsLink);
std::optional<std::uint64_t> freeSpaceIn(const std::filesystem::path& folder);
std::optional<std::uint64_t> sizeOfFile(const std::filesystem::path& file);
DiskResult listFiles(const std::filesystem::path& folder, std::vector<FileInFolder>& files, ResultOfError resultOf);
DiskResult listFolderNames(const std::filesystem::path& folder, std::vector<std::string>& names, ResultOfError resultOf);
/// Whether the system hides this folder from people, such as the one for deleted files.
using IsHidden = bool (*)(const std::filesystem::directory_entry& folder);
DiskResult browseFolder(const std::filesystem::path& folder, const std::function<bool(std::string_view)>& isWanted,
                        const GoOn& goOn, std::vector<NameToShow>& found, ResultOfError resultOf, IsHidden isHidden);
/// Whether this name leads to nothing at all, and not to a file or folder that is there. A link to nothing leads to
/// nothing even when the system cannot tell what it is.
bool leadsToNothing(const std::filesystem::path& path, DiskResult whyUnknown);
DiskResult namesOfLinksToMissingDrives(const std::filesystem::path& folder, std::vector<std::string>& names,
                                       ResultOfError resultOf);
/// The folder that is only there as long as the drive is. No disk is asked.
std::filesystem::path topOfDrive(const std::filesystem::path& path);
bool isTopOfDrive(const std::filesystem::path& folder);
/// "C:\Songs\" is the same folder as "C:\Songs".
std::filesystem::path withoutSeparatorAtEnd(const std::filesystem::path& folder);
/// Whether the drive that this path is on is not there now.
bool isDriveOut(const std::filesystem::path& path);
DiskResult setTimeOfChange(const std::filesystem::path& file, std::filesystem::file_time_type time, ResultOfError resultOf);
DiskResult makeFolders(const std::filesystem::path& folder, ResultOfError resultOf);

} // namespace iconsequence
