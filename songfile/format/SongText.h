#pragma once

#include "core/model/Song.h"
#include "core/support/Result.h"
#include "songfile/format/ReadReport.h"
#include "songfile/format/SoundRules.h"

#include <string>
#include <string_view>

namespace iconsequence {

// The contents of a song file, as docs/spec/saving-and-export.md describes them.

struct OpenedSong {
    Song song;
    ReadReport report;
};

/// The song as it comes back after saving and opening: every setting of every instrument filled in, patterns
/// sorted by number, and no empty patterns that never play.
Song finishedSong(Song song, const SoundRules& rules);

/// The same song always gives the same text. Fails when the song is over one of the limits in FileLimits.h.
Result<std::string> songToText(const Song& song, const SoundRules& rules);

/// Whether songToText() would succeed. Ask this before a sound from a file goes into the open song.
Status checkSongFits(const Song& song, const SoundRules& rules);

/// Never trusts the text: wrong, cut short or hostile text gives an Error. A song that comes back is a
/// finished one that passes findProblem() and can be saved.
Result<OpenedSong> songFromText(std::string_view text, const SoundRules& rules);

} // namespace iconsequence
