// STUB: MIDI export is not built yet.

#include "export/midi/MidiExport.h"

namespace iconsequence {

Status exportMidi(const Song&, const std::filesystem::path&, const JobControl&)
{
    return Error{ErrorKind::notBuiltYet, "MIDI export is not built yet."};
}

} // namespace iconsequence
