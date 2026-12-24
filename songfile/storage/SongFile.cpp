// STUB: saving and opening are not built yet.

#include "songfile/storage/SongFile.h"

namespace iconsequence {

Status saveSong(const Song&, const std::filesystem::path&, const JobControl&)
{
    return Error{ErrorKind::notBuiltYet, "Saving songs is not built yet."};
}

Result<Song> loadSong(const std::filesystem::path&, const JobControl&)
{
    return Error{ErrorKind::notBuiltYet, "Opening songs is not built yet."};
}

} // namespace iconsequence
