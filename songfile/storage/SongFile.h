#pragma once

#include "core/model/Song.h"
#include "core/support/JobControl.h"
#include "core/support/Result.h"

#include <filesystem>
#include <string_view>

namespace iconsequence {

/// The ending of our project files.
inline constexpr std::string_view songFileExtension = ".iconseq";

/// Writes the whole song, or fails and leaves any older file at this path as it was.
Status saveSong(const Song& song, const std::filesystem::path& path, const JobControl& job = {});

Result<Song> loadSong(const std::filesystem::path& path, const JobControl& job = {});

} // namespace iconsequence
