#pragma once

#include "songfile/storage/Disk.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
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
DiskResult setTimeOfChange(const std::filesystem::path& file, std::filesystem::file_time_type time, ResultOfError resultOf);
DiskResult makeFolders(const std::filesystem::path& folder, ResultOfError resultOf);

} // namespace iconsequence
