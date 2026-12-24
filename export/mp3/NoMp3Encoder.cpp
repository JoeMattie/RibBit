// STUB: only Windows has an MP3 encoder of its own. Which one to use elsewhere is not decided.

#include "export/mp3/Mp3Encoder.h"

namespace iconsequence {

Result<std::unique_ptr<Mp3Encoder>> makeMp3Encoder(int)
{
    return Error{ErrorKind::encoderMissing, "This computer cannot make MP3 files yet. WAV works."};
}

} // namespace iconsequence
