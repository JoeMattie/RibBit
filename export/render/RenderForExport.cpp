#include "export/render/RenderForExport.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace iconsequence {

namespace {

constexpr double longestTailSeconds = 10;
constexpr double tailFadeSeconds = 2;   // Only when the tail gets to its longest.
constexpr double cutFadeSeconds = 0.005; // Hides the click of a hard cut.

double tailSeconds(SongEnd end)
{
    return end == SongEnd::soundsFadeOut ? longestTailSeconds : 0;
}

/// Passes sound on, but holds back the last part, until it is known whether the sound gets to the limit.
/// Only then is that part faded to silence.
class FadeAtLimit {
public:
    FadeAtLimit(std::int64_t limitFrames, std::int64_t fadeFrameCount, RenderedSong& output)
        : limit(limitFrames), fadeStart(std::max<std::int64_t>(0, limitFrames - fadeFrameCount)), out(output)
    {
    }

    Status add(StereoBlock block)
    {
        const auto before = static_cast<int>(std::clamp<std::int64_t>(fadeStart - done, 0, block.frames()));
        done += block.frames();
        const StereoBlock held = block.part(before, block.frames() - before);
        left.insert(left.end(), held.left.begin(), held.left.end());
        right.insert(right.end(), held.right.begin(), held.right.end());
        return out.add(block.part(0, before));
    }

    Status finish()
    {
        if (done >= limit) {
            const std::size_t count = left.size();
            for (std::size_t i = 0; i < count; ++i) {
                const float gain = static_cast<float>(count - 1 - i) / static_cast<float>(count);
                left[i] *= gain;
                right[i] *= gain;
            }
        }
        return out.add({left, right});
    }

private:
    std::int64_t limit;
    std::int64_t fadeStart;
    RenderedSong& out;
    std::int64_t done = 0;
    std::vector<float> left;
    std::vector<float> right;
};

bool hasNoteThatPlays(const Pattern& pattern)
{
    const auto played = static_cast<std::ptrdiff_t>(playedStepCount(pattern));
    return std::ranges::any_of(pattern.slots, [&](const auto& track) {
        return std::any_of(track.begin(), track.begin() + played,
            [](const Slot& slot) { return std::holds_alternative<Note>(slot); });
    });
}

bool hasNoteToExport(const Song& song, const PositionRange& range)
{
    for (int position = range.first; position <= range.last; ++position) {
        const Pattern* pattern = song.findPattern(song.order.at(static_cast<std::size_t>(position)));
        if (pattern && hasNoteThatPlays(*pattern))
            return true;
    }
    return false;
}

std::optional<Error> findReasonNotToExport(const Song& song, const ExportSoundOptions& options)
{
    if (auto nothing = whyNothingToExport(song, options.positions))
        return nothing;

    std::error_code problem;
    const auto space = std::filesystem::space(options.scratchFolder, problem);
    const auto bytesNeeded = static_cast<std::uintmax_t>(mostFramesOf(song, options)) * 2 * sizeof(float);
    return problem ? std::nullopt : spaceProblem(bytesNeeded, space.available);
}

} // namespace

std::optional<Error> whyNothingToExport(const Song& song, std::optional<PositionRange> positions)
{
    if (const auto problem = findProblem(song))
        return Error{ErrorKind::refused, *problem};
    const int lastInSong = static_cast<int>(song.order.size()) - 1;
    const PositionRange range = positions.value_or(PositionRange{0, lastInSong});
    if (range.first < 0 || range.first > range.last || range.last > lastInSong)
        return Error{ErrorKind::refused, "There is no such position in the song."};
    if (!hasNoteToExport(song, range))
        return Error{ErrorKind::refused, "There are no notes to export."};
    return std::nullopt;
}

std::int64_t mostFramesOf(const Song& song, const ExportSoundOptions& options)
{
    return songFrames(song, options.sampleRate, options.positions)
        + std::llround(tailSeconds(options.end) * options.sampleRate);
}

std::optional<Error> spaceProblem(std::uintmax_t bytesNeeded, std::uintmax_t bytesFree)
{
    if (bytesNeeded <= bytesFree)
        return std::nullopt;
    constexpr std::uintmax_t megabyte = 1'000'000;
    const std::uintmax_t megabytes = (bytesNeeded + megabyte - 1) / megabyte;
    return Error{ErrorKind::cannotWrite,
        "Not enough space on this drive. This export needs about " + std::to_string(megabytes) + " MB."};
}

Result<RenderedSong> renderForExport(const Song& song, const ExportSoundOptions& options, const JobControl& job)
{
    if (auto reason = findReasonNotToExport(song, options))
        return *std::move(reason);

    auto sound = RenderedSong::create(options.scratchFolder, options.sampleRate);
    if (!sound)
        return sound;
    RenderedSong rendered = std::move(sound).value();

    const double fadeSeconds = options.end == SongEnd::soundsFadeOut ? tailFadeSeconds : cutFadeSeconds;
    FadeAtLimit ending(mostFramesOf(song, options), std::llround(fadeSeconds * options.sampleRate), rendered);
    const RenderOptions renderOptions{options.sampleRate, tailSeconds(options.end), options.positions};
    const Status played = renderSong(song, renderOptions, [&](StereoBlock block) { return ending.add(block); }, job);
    if (!played)
        return played.error();
    if (const Status finished = ending.finish(); !finished)
        return finished.error();
    return rendered;
}

} // namespace iconsequence
