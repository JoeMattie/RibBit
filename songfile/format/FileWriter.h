#pragma once

#include "core/model/Song.h"
#include "songfile/format/SoundRules.h"

#include <optional>
#include <string>

namespace iconsequence {

// Both take what finishedSong() or finishedSound() returned. Nothing comes back when it is over a limit.
// They measure a sound by the space it takes inside a song, where it sits one level deeper.

std::optional<std::string> writeFinishedSong(const Song& song, const SoundRules& rules);
std::optional<std::string> writeFinishedSound(const Instrument& sound, const SoundRules& rules);

} // namespace iconsequence
