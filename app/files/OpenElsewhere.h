#pragma once

#include "Paths.h"
#include "songfile/storage/SeveralFiles.h"
#include "songfile/storage/WhichSong.h"

#include <filesystem>
#include <optional>
#include <vector>

namespace iconsequence {

// The other of two songs that are open, as far as the disk knows it. Its file is not written, renamed, moved or deleted
// from here. All of this looks at the disk.
struct OpenElsewhere {
    WhichSong place;
    std::vector<std::filesystem::path> files; // More than one while nobody knows how its last Save as ended. Or none.
    // Those that are on their way into the other song, or that it is being saved into, until their drive has said where
    // they lead.
    std::vector<std::filesystem::path> unanswered = {};

    bool isEmpty() const { return files.empty() && unanswered.empty(); }
    LeadsToOpenSong has(Disk&, const std::filesystem::path& file) const;
    // The same, but where it matters it asks the drives that have not answered, and waits for them.
    LeadsToOpenSong hasOnceAnswered(Disk&, const std::filesystem::path& file) const;

    struct Hit {
        std::filesystem::path file;
        LeadsToOpenSong isIt; // Never no.
    };
    // The first of these files that is the other song, or that would get its place.
    std::optional<Hit> firstOf(Disk&, const std::vector<FileStep>&) const;
    struct Sorted {
        std::vector<FileStep> steps;
        std::vector<FileThatStays> stay; // The other song, and why.
    };
    Sorted sorted(Disk&, const std::vector<FileStep>&) const;
};

} // namespace iconsequence
