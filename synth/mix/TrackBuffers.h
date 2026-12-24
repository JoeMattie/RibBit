#pragma once

#include "core/model/Pattern.h"
#include "synth/mix/StereoBlock.h"

#include <array>
#include <cstddef>
#include <vector>

namespace iconsequence {

/// Each track's own sound for one block, before it is mixed.
using TrackBlocks = std::array<StereoBlock, trackCount>;

/// Owns the memory behind TrackBlocks.
class TrackBuffers {
public:
    explicit TrackBuffers(int mostFrames) : frames(static_cast<std::size_t>(mostFrames)), samples(2 * trackCount * frames)
    {
    }

    TrackBlocks blocks(int frameCount)
    {
        TrackBlocks result;
        std::span<float> rest(samples);
        for (StereoBlock& block : result) {
            block = StereoBlock{rest.first(frames), rest.subspan(frames, frames)}.part(0, frameCount);
            rest = rest.subspan(2 * frames);
        }
        return result;
    }

private:
    std::size_t frames;
    std::vector<float> samples;
};

} // namespace iconsequence
