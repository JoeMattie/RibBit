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
bool leadToSameFile(const std::filesystem::path& one, const std::filesystem::path& other);
std::optional<std::uint64_t> freeSpaceIn(const std::filesystem::path& folder);
DiskResult listFiles(const std::filesystem::path& folder, std::vector<FileInFolder>& files, ResultOfError resultOf);
DiskResult listFolderNames(const std::filesystem::path& folder, std::vector<std::string>& names, ResultOfError resultOf);
DiskResult makeFolders(const std::filesystem::path& folder, ResultOfError resultOf);

} // namespace iconsequence
