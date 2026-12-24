#pragma once

#include "core/model/Instrument.h"
#include "core/support/Result.h"
#include "songfile/format/ReadReport.h"
#include "songfile/format/SoundRules.h"

#include <string>
#include <string_view>

namespace iconsequence {

// The contents of a sound file, which holds one instrument: a preset that a person has saved.

struct OpenedSound {
    Instrument sound;
    ReadReport report;
};

/// The sound as it comes back after saving and opening, with every setting filled in.
Instrument finishedSound(Instrument sound, const SoundRules& rules);

/// The same sound always gives the same text. Fails when it is too big to go into a song.
Result<std::string> soundToText(const Instrument& sound, const SoundRules& rules);

/// Never trusts the text. A sound that comes back fits into a song by itself. Whether it still fits into the
/// one that is open is for checkSongFits() to say.
Result<OpenedSound> soundFromText(std::string_view text, const SoundRules& rules);

/// What opening this sound says once it has been saved here. It keeps what a newer version has put into it, but not
/// the version number of the file it came from.
ReadReport reportOnceSaved(const Instrument& sound, const SoundRules& rules);

} // namespace iconsequence
