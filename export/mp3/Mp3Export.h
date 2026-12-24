#pragma once

#include "core/support/JobControl.h"
#include "core/support/Result.h"
#include "export/mp3/Mp3Encoder.h"
#include "export/render/ByteReceiver.h"
#include "export/render/RenderedSong.h"
#include "export/render/SongTags.h"

#include <cstdint>

namespace iconsequence {

enum class Mp3Quality { high, medium, smallFile };

/// 320, 192 or 128.
int kilobitsPerSecond(Mp3Quality quality);

/// Asks the computer for an encoder. The Error says what to show next to the greyed out choice.
Status canExportMp3();

/// Writes the song as an MP3 file. Make the RenderedSong with renderForExport(), at 44,100 samples a second.
Status writeMp3(RenderedSong& sound, Mp3Quality quality, const SongTags& tags, const ByteReceiver& receive,
    const JobControl& job = {});

/// The same with an encoder of your own.
Status writeMp3(RenderedSong& sound, Mp3Encoder& encoder, const SongTags& tags, const ByteReceiver& receive,
    const JobControl& job = {});

/// About the size of the file.
std::uintmax_t mp3Bytes(std::int64_t frames, Mp3Quality quality);

} // namespace iconsequence
