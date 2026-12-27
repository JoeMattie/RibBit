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
//
// A link that leads nowhere is removed instead: neither system puts one there, and nothing is in it.
bool moveToRecycleBin(const std::filesystem::path&);

// What each system does, for the function above.
bool letSystemRecycle(const std::filesystem::path&);

} // namespace iconsequence
