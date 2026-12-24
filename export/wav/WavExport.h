#pragma once

#include "core/model/Song.h"
#include "core/support/JobControl.h"
#include "core/support/Result.h"

#include <filesystem>

namespace iconsequence {

struct WavOptions {
    int sampleRate = 44100;
    int bitsPerSample = 16; ///< 16 or 24.
    double longestTailSeconds = 10; ///< See RenderOptions in export/render/SongRender.h.
};

/// Writes the whole song to a WAV file. After an Error or a cancel, no half-written file is left behind.
Status exportWav(
    const Song& song, const std::filesystem::path& path, const WavOptions& options = {}, const JobControl& job = {});

} // namespace iconsequence
