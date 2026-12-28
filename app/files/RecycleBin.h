#pragma once

#include <filesystem>

namespace iconsequence {

// Moves a file to the Recycle Bin of Windows or the Trash of a Mac, and returns whether it is gone from its place.
// A file stays where it is when the system says that it cannot go there, for example because recycling is switched
// off for its drive. A file that is larger than the whole Recycle Bin is another matter: Windows probably still
// deletes it for good, and this returns true. That was never tried.
//
// It can take a while, so it does not belong on the screen's thread. Windows has a file of its own for this:
// app_files_windows.cpp.
bool moveToRecycleBin(const std::filesystem::path&);

// On Windows, a virus scanner or OneDrive may hold a file for a moment, and the Recycle Bin does not wait for them.
// This waits for up to two seconds, and does nothing on a Mac. The file can be another one afterwards, so look at it
// again.
void waitUntilFree(const std::filesystem::path&);

} // namespace iconsequence
