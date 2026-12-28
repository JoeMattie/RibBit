#pragma once

#include "Paths.h"
#include "songfile/storage/WhichSong.h"

#include <filesystem>
#include <vector>

namespace iconsequence {

// The other of two songs that are open, as far as the disk knows it.
struct OpenElsewhere {
    WhichSong place;
    std::vector<std::filesystem::path> files; // More than one while nobody knows how its last Save as ended. Or none.

    // This looks at the disk.
    LeadsToOpenSong has(Disk&, const std::filesystem::path& file) const;
};

} // namespace iconsequence
