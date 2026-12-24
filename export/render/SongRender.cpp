#include "export/render/SongRender.h"

#include "core/playback/Timing.h"
#include "synth/engine/SongPlayer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace iconsequence {

namespace {

constexpr int blockFrames = 4096;

double framesInSong(const Song& song, double sampleRate)
{
    std::int64_t ticks = 0;
    for (const PatternId id : song.order)
        if (const Pattern* pattern = song.findPattern(id))
            ticks += stepStartTick(playedStepCount(*pattern), song.shuffle);
    return exactFrame(static_cast<double>(ticks), song.tempo, sampleRate);
}

} // namespace

Status renderSong(
    const Song& song, const RenderOptions& options, const SoundReceiver& receive, const JobControl& job)
{
    if (const auto problem = findProblem(song))
        return Error{ErrorKind::refused, *problem};

    const PlayableSong playable(std::make_shared<const Song>(song));
    const std::int64_t songFrames = std::llround(framesInSong(song, options.sampleRate));
    const std::int64_t mostFrames = songFrames + std::llround(options.longestTailSeconds * options.sampleRate);
    if (songFrames == 0)
        return Error{ErrorKind::refused, "There is nothing to export: every pattern has a break on step 1."};

    SongPlayer player(options.sampleRate);
    player.setOptions({.loopPattern = false, .repeatSong = false});
    player.play(startOfSong(song));

    std::vector<float> left(blockFrames);
    std::vector<float> right(blockFrames);
    for (std::int64_t done = 0; done < mostFrames;) {
        if (job.cancelled())
            return Error{ErrorKind::cancelled, "The export was cancelled."};
        if (done >= songFrames && player.state() != PlayState::playing && player.isSilent())
            break;
        const std::int64_t untilEdge = (done < songFrames ? songFrames : mostFrames) - done;
        const StereoBlock whole{left, right};
        const StereoBlock block = whole.part(0, static_cast<int>(std::min<std::int64_t>(blockFrames, untilEdge)));
        player.render(playable, block);
        if (const Status status = receive(block); !status)
            return status;
        done += block.frames();
        job.report(std::min(1.0, static_cast<double>(done) / static_cast<double>(songFrames)));
    }
    return Done{};
}

} // namespace iconsequence
