#pragma once

#include "core/model/Song.h"
#include "core/support/JobControl.h"
#include "core/support/Result.h"
#include "export/render/RenderedSong.h"
#include "export/render/SongRender.h"

#include <cstdint>
#include <filesystem>
#include <optional>

namespace iconsequence {

enum class SongEnd {
    soundsFadeOut,  ///< The file goes on until the last sound has ended, or for 10 seconds at most.
    stopAtLastStep  ///< The file is exactly as long as the song, for loops.
};

struct ExportSoundOptions {
    SongEnd end = SongEnd::soundsFadeOut;
    /// The private folder of the app. It must exist.
    std::filesystem::path scratchFolder;
    double sampleRate = 44100;
    /// Which part of the song to export. Empty for all of it.
    std::optional<PositionRange> positions = {};
};

/// Why there is nothing to make a file of in this song, or in this part of it. Empty when there is. It is quick, so ask
/// before the person chooses a name.
std::optional<Error> whyNothingToExport(const Song& song, std::optional<PositionRange> positions = {});

/// Plays the song into a RenderedSong, with the ending faded as the spec says. This is the slow part of
/// an export as sound. Then write the file with writeWav() or writeMp3().
Result<RenderedSong> renderForExport(const Song& song, const ExportSoundOptions& options, const JobControl& job = {});

/// The most frames that renderForExport() can make of this song, to work out how much space a file needs.
std::int64_t mostFramesOf(const Song& song, const ExportSoundOptions& options);

/// What to tell the person when something needs more space than there is. Empty when it fits.
std::optional<Error> spaceProblem(std::uintmax_t bytesNeeded, std::uintmax_t bytesFree);

} // namespace iconsequence
