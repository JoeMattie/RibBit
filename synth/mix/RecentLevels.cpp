#include "synth/mix/RecentLevels.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <span>

namespace iconsequence {

RecentLevels::RecentLevels(int mostFrames, int mostFramesLate)
    : framesKept(static_cast<std::size_t>(mostFramesLate))
    , framesOfTrack(framesKept + static_cast<std::size_t>(mostFrames))
    , samples(trackCount * 2 * framesOfTrack)
{
}

SidechainSounds RecentLevels::listenTo(const TrackBlocks& tracks, const Wanted& wanted)
{
    SidechainSounds heard;
    const std::size_t frames = tracks.front().left.size();
    constexpr float scale = headroom / fullLevel;
    const auto storeSide = [&](std::span<float> all, std::span<const float> incoming, bool known) {
        const std::span<float> before = all.first(framesKept);
        if (known)
            std::ranges::copy(all.subspan(framesOfLastBlock, framesKept), before.begin());
        else
            std::ranges::fill(before, 0.0f);
        const std::span<float> now = all.subspan(framesKept, frames);
        for (std::size_t frame = 0; frame < frames; ++frame)
            now[frame] = scale * incoming[frame];
        return all.first(framesKept + frames);
    };
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        if (!wanted[track])
            continue;
        const std::size_t start = 2 * track * framesOfTrack;
        const auto& [left, right] = tracks[track];
        heard[track] = {
            .left = storeSide(std::span(samples).subspan(start, framesOfTrack), left, isKnown[track]),
            .right = storeSide(std::span(samples).subspan(start + framesOfTrack, framesOfTrack), right, isKnown[track]),
        };
    }
    isKnown = wanted;
    framesOfLastBlock = frames;
    return heard;
}

} // namespace iconsequence
