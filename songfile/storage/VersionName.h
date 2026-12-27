#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence {

/// Which version of a song a file name stands for. This is "Versions in file names" in
/// docs/spec/saving-and-export.md.
struct VersionName {
    std::string song;                  ///< What stands before the version, "Night bus". Without one, the whole name.
    std::string sign;                  ///< Between the song and the number: " v", "_" or " (". Empty without a version.
    std::uint32_t number = 0;
    std::string next;                  ///< For the next version. No name in the folder has it. It can be too long.
    std::vector<std::string> versions; ///< The names in the folder that are versions of this song, the oldest first.
};

/// All names are without their ending. The name itself may be in the folder or not. So for a new name, `versions` says
/// whether its song is there already.
VersionName versionOf(std::string_view name, const std::vector<std::string>& namesInFolder);

} // namespace iconsequence
