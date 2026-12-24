#pragma once

#include "core/model/Pattern.h"
#include "synth/mix/StereoBlock.h"

#include <array>
#include <vector>

namespace iconsequence {

/// Each track's own sound for one block, before it is mixed.
using TrackBlocks = std::array<StereoBlock, trackCount>;

/// Owns the memory behind TrackBlocks.
class TrackBuffers {
public:
    explicit TrackBuffers(int mostFrames) : frames(mostFrames), samples(std::size_t{2} * trackCount * mostFrames) {}

    TrackBlocks blocks(int frameCount)
    {
        TrackBlocks result;
        std::span<float> rest(samples);
        for (StereoBlock& block : result) {
            block = {rest.subspan(0, frameCount), rest.subspan(frames, frameCount)};
            rest = rest.subspan(std::size_t{2} * frames);
        }
        return result;
    }

private:
    int frames;
    std::vector<float> samples;
};

} // namespace iconsequence
