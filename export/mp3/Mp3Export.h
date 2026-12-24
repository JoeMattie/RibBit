#pragma once

#include "core/model/Song.h"
#include "core/support/JobControl.h"
#include "core/support/Result.h"

#include <filesystem>

namespace iconsequence {

struct Mp3Options {
    int sampleRate = 44100;
    int kilobitsPerSecond = 256;
    double longestTailSeconds = 10; ///< See RenderOptions in export/render/SongRender.h.
};

/// False when this computer has no MP3 encoder. The app should then explain it and offer WAV.
bool canExportMp3();

/// Writes the whole song to an MP3 file. After an Error or a cancel, no half-written file is left behind.
Status exportMp3(
    const Song& song, const std::filesystem::path& path, const Mp3Options& options = {}, const JobControl& job = {});

} // namespace iconsequence
