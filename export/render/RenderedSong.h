#pragma once

#include "core/support/JobControl.h"
#include "core/support/Result.h"
#include "export/render/SongRender.h"
#include "synth/mix/LufsMeter.h"
#include "synth/mix/StereoBlock.h"

#include <cstdint>
#include <filesystem>
#include <memory>

namespace iconsequence {

/// How much space a RenderedSong of this length needs in its folder.
std::uint64_t scratchBytes(std::int64_t frames);

/// An Error of the kind cancelled if the person asked to stop, so that no more output is made.
Status stopIfCancelled(const JobControl& job);

/// A song as sound, ready to go into a file of any format.
///
/// It is kept in full precision in a scratch file, because the loudest sample has to be known before
/// the first one is written. The scratch file is deleted together with this object. Only a crash leaves
/// one behind: a file in this folder whose name begins with scratchFilePrefix can always be deleted.
class RenderedSong {
public:
    static constexpr const char* scratchFilePrefix = "export-";

    /// `folder` must exist. Use the private folder of the app.
    static Result<RenderedSong> create(const std::filesystem::path& folder, double sampleRate);

    RenderedSong(RenderedSong&&) noexcept;
    RenderedSong& operator=(RenderedSong&&) noexcept;
    ~RenderedSong();

    /// Adds sound to the end. An Error if it holds something that is not a number.
    Status add(StereoBlock block);

    double sampleRate() const { return rate; }
    std::int64_t frames() const { return frameCount; }
    bool isSilent() const { return loudest == 0; }

    /// How much play() turns the song down, because it goes past full scale. The mixer prevents that, so
    /// this is 0 unless something is wrong after its limiter.
    double decibelsTurnedDown() const;

    /// Whole-song BS.1770-4 gated integrated LUFS and sample peak dBFS computed in one pass during add(),
    /// accounting for decibelsTurnedDown().
    ExportLoudness loudness() const;

    /// Passes on all the sound from the start. Call it as often as you like.
    Status play(const SoundReceiver& receive, const JobControl& job = {});

private:
    class ScratchFile;
    RenderedSong(std::unique_ptr<ScratchFile> newFile, double sampleRate);

    std::unique_ptr<ScratchFile> file;
    double rate;
    std::int64_t frameCount = 0;
    float loudest = 0;
    IntegratedLufs lufsMeter;
};

} // namespace iconsequence
