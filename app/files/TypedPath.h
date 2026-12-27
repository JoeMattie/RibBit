#pragma once

#include <string>
#include <string_view>

namespace iconsequence {

// Where somebody types a path.
struct TypedIn {
    std::string folder; // The one that is shown, as a whole path. Empty when none is.
    std::string home;   // The person's own folder.
#ifdef _WIN32
    bool isOnWindows = true;
#else
    bool isOnWindows = false;
#endif
};

// The whole path to what a person has typed or pasted. It asks no disk, so there may be nothing.
//
// It takes what Explorer, Finder and other programs give for a path, and a way that begins in the folder that is shown.
// Empty when this cannot lead to a folder on a drive.
std::string wholePath(std::string_view typed, const TypedIn&);

} // namespace iconsequence
