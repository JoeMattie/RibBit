#pragma once

#include <filesystem>

namespace iconsequence {

// Moves a file to the Recycle Bin of Windows or the Trash of a Mac, and returns whether it is gone from its place.
// A file that cannot go there stays where it is. It is never deleted for good.
//
// It can take a while, so it does not belong on the screen's thread. Windows has a file of its own for this:
// app_files_windows.cpp.
bool moveToRecycleBin(const std::filesystem::path&);

} // namespace iconsequence
