#include "export/render/SongRender.h"

#include "core/playback/Timing.h"
#include "export/render/NoTinyNumbers.h"
#include "synth/engine/SongPlayer.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace iconsequence {

namespace {

constexpr int blockFrames = 4096;

bool isInSong(const PositionRange& range, const Song& song)
{
    return range.first >= 0 && range.first <= range.last && range.last < static_cast<int>(song.order.size());
}

Song onlyPositions(Song song, const PositionRange& range)
{
    song.order = {song.order.begin() + range.first, song.order.begin() + range.last + 1};
    return song;
}

Status renderWhole(const Song& song,
    const Surroundings& surroundings,
    const RenderOptions& options,
    const SoundReceiver& receive,
    const JobControl& job)
{
    const std::int64_t lastStepEnd = songFrames(song, options.sampleRate);
    const std::int64_t mostFrames = lastStepEnd + std::llround(options.longestTailSeconds * options.sampleRate);
    if (lastStepEnd == 0)
        return Error{ErrorKind::refused, "There are no notes to export."};

    const PlayableSong playable(std::make_shared<const Song>(song), surroundings);
    SongPlayer player(options.sampleRate, {.loopPattern = false, .repeatSong = false});
    player.makeRoomFor(song);
    player.play(startOfSong(song));

    std::vector<float> left(blockFrames);
    std::vector<float> right(blockFrames);
    const auto render = [&](StereoBlock block) {
        const NoTinyNumbers inEffects; // Not in receive(), which has its own way to calculate.
        return player.render(playable, block);
    };

    // The limiter holds the first sample while the player applies opening automation.
    render(StereoBlock{left, right}.part(0, 1));
    // The combined latency of the effects and limiter can exceed one block at high sample rates.
    for (int remaining = player.heardDelayFrames(song) - 1; remaining > 0;) {
        const int frames = std::min(remaining, blockFrames);
        render(StereoBlock{left, right}.part(0, frames));
        remaining -= frames;
    }
    const int delay = player.delayFrames(); // Of the limiter alone. The player is not silent before a Maximizer is.
    int framesOnTheWay = player.isSilent() ? 0 : delay;

    for (std::int64_t done = 0; done < mostFrames;) {
        if (job.cancelled())
            return Error{ErrorKind::cancelled, "The export was cancelled."};
        const bool everythingHasEnded = player.isSilent();
        if (done >= lastStepEnd && everythingHasEnded && framesOnTheWay == 0)
            break;
        std::int64_t frames = (done < lastStepEnd ? lastStepEnd : mostFrames) - done;
        // After the last step, wait only for what is still on its way through the limiter.
        if (done >= lastStepEnd && everythingHasEnded)
            frames = std::min<std::int64_t>(frames, framesOnTheWay);
        const StereoBlock whole{left, right};
        const StereoBlock block = whole.part(0, static_cast<int>(std::min<std::int64_t>(blockFrames, frames)));
        const Levels levels = render(block);
        if (Status status = receive(block); !status)
            return status;
        done += block.frames();
        // A note can start and end inside a block while isSilent() is true both before and after it.
        // The track levels tell that sound is still on its way through the limiter.
        const bool soundInBlock = std::any_of(
            levels.tracks.begin(), levels.tracks.end(), [](float level) { return level > 0.0f; });
        if (everythingHasEnded && !soundInBlock && player.isSilent())
            framesOnTheWay = std::max(0, framesOnTheWay - block.frames());
        else
            framesOnTheWay = delay;
        job.report(std::min(1.0, static_cast<double>(done) / static_cast<double>(lastStepEnd)));
    }
    return Done{};
}

} // namespace

std::int64_t songFrames(const Song& song, double sampleRate, std::optional<PositionRange> positions)
{
    if (positions)
        return isInSong(*positions, song) ? songFrames(onlyPositions(song, *positions), sampleRate) : 0;

    std::int64_t ticks = 0;
    for (const Column& column : song.order)
        ticks += stepStartTick(playedStepCount(song, column), song.shuffle);
    return std::llround(exactFrame(static_cast<double>(ticks), song.tempo, sampleRate));
}

Status renderSong(
    const Song& song, const RenderOptions& options, const SoundReceiver& receive, const JobControl& job)
{
    if (const auto problem = findProblem(song))
        return Error{ErrorKind::refused, *problem};
    if (!options.positions)
        return renderWhole(song, {}, options, receive, job);
    if (!isInSong(*options.positions, song))
        return Error{ErrorKind::refused, "There is no such position in the song."};
    const std::span<const Column> order(song.order);
    const Surroundings surroundings{.before = order.first(static_cast<std::size_t>(options.positions->first)),
        .after = order.subspan(static_cast<std::size_t>(options.positions->last) + 1)};
    return renderWhole(onlyPositions(song, *options.positions), surroundings, options, receive, job);
}

} // namespace iconsequence
