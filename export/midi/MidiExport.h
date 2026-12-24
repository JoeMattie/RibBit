#pragma once

#include "core/model/Song.h"
#include "core/support/JobControl.h"
#include "core/support/Result.h"

#include <filesystem>

namespace iconsequence {

/// Writes the whole song, as it plays, to a standard MIDI file. Pattern breaks, playing order and shuffle
/// count: walk the song with nextPosition() and time it with stepStartTick(), so it matches playback.
Status exportMidi(const Song& song, const std::filesystem::path& path, const JobControl& job = {});

} // namespace iconsequence
