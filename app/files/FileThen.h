#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNote.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace iconsequence {

// A file at the moment when the app asks whether to delete it. The answer is only about that one: until then, somebody
// can have put another stick into its place, or another program another file.
struct FileThen {
    std::filesystem::path place; // The file itself, with the links on the way to its folder followed.
    std::filesystem::path homeFolder; // Around the file. Empty when it is in none of the app's own.
    HomeThen home;
    std::optional<Checksum> content; // Not of a file that is only in the cloud: it would have to come from there first.
    std::optional<std::uint64_t> size;
    std::optional<std::filesystem::file_time_type> changed;
    bool isLink = false;
    bool leadsNowhere = false; // A link that nobody can follow, because its file or its drive has gone.
};

FileThen fileNow(Disk&, const std::vector<std::filesystem::path>& homes, const std::filesystem::path& file);

enum class IsItStillThere { yes, gone, anotherOne, inAnotherHome, nobodyKnows };
IsItStillThere isItStillThere(Disk&, const std::filesystem::path& file, const FileThen& then);

// Whether a file with this name would get the place of that one, also through a link or with another spelling. This asks
// the drive of the name. The one of the other file may not answer any more, so it is asked only if it can be the same.
// Nothing when nobody can say.
std::optional<bool> takesPlaceOf(Disk&, const std::filesystem::path& name, const FileThen& then);

} // namespace iconsequence
