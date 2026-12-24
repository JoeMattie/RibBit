// STUB: the project file format is not built yet.

#include "songfile/format/SongText.h"

namespace iconsequence {

std::string songToText(const Song&)
{
    return {};
}

Result<Song> songFromText(std::string_view)
{
    return Error{ErrorKind::notBuiltYet, "Opening songs is not built yet."};
}

} // namespace iconsequence
