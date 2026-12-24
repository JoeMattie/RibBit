#pragma once

#include "core/support/JobControl.h"
#include "core/support/Result.h"
#include "export/render/ByteReceiver.h"
#include "export/render/RenderedSong.h"
#include "export/render/SongTags.h"

#include <cstdint>

namespace iconsequence {

enum class WavQuality {
    bits16,
    bits24 ///< For editing in another program.
};

/// Writes the song as a WAV file. Make the RenderedSong with renderForExport().
Status writeWav(RenderedSong& sound, WavQuality quality, const SongTags& tags, const ByteReceiver& receive,
    const JobControl& job = {});

/// The size of the file, apart from the few bytes for the title and the author.
std::uintmax_t wavBytes(std::int64_t frames, WavQuality quality);

} // namespace iconsequence
