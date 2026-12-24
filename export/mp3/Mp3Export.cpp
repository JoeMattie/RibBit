// STUB: MP3 export is not built yet.

#include "export/mp3/Mp3Export.h"

namespace iconsequence {

bool canExportMp3()
{
    return false;
}

Status exportMp3(const Song&, const std::filesystem::path&, const Mp3Options&, const JobControl&)
{
    return Error{ErrorKind::notBuiltYet, "MP3 export is not built yet."};
}

} // namespace iconsequence
