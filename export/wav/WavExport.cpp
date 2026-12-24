// STUB: WAV export is not built yet.

#include "export/wav/WavExport.h"

namespace iconsequence {

Status exportWav(const Song&, const std::filesystem::path&, const WavOptions&, const JobControl&)
{
    return Error{ErrorKind::notBuiltYet, "WAV export is not built yet."};
}

} // namespace iconsequence
