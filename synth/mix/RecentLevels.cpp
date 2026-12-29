#include "synth/mix/RecentLevels.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace iconsequence {

RecentLevels::RecentLevels(int mostFrames, int mostFramesLate)
    : framesKept(static_cast<std::size_t>(mostFramesLate))
    , framesOfTrack(framesKept + static_cast<std::size_t>(mostFrames))
    , levels(trackCount * framesOfTrack)
{
}

SidechainLevels RecentLevels::listenTo(const TrackBlocks& tracks, const Wanted& wanted)
{
    SidechainLevels heard;
    const std::size_t frames = tracks.front().left.size();
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        if (!wanted[track])
            continue;
        const std::span<float> all = std::span(levels).subspan(track * framesOfTrack, framesOfTrack);
        const std::span<float> before = all.first(framesKept);
        if (isKnown[track])
            std::ranges::copy(all.subspan(framesOfLastBlock, framesKept), before.begin());
        else
            std::ranges::fill(before, 0.0f);
        const std::span<float> now = all.subspan(framesKept, frames);
        const auto& [left, right] = tracks[track];
        for (std::size_t frame = 0; frame < frames; ++frame)
            now[frame] = headroom / fullLevel * std::max(std::abs(left[frame]), std::abs(right[frame]));
        heard[track] = all.first(framesKept + frames);
    }
    isKnown = wanted;
    framesOfLastBlock = frames;
    return heard;
}

} // namespace iconsequence
