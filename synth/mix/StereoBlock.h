#pragma once

#include <algorithm>
#include <span>

namespace iconsequence {

/// A stretch of stereo sound held somewhere else. Both sides are the same length.
struct StereoBlock {
    std::span<float> left;
    std::span<float> right;

    int frames() const { return static_cast<int>(left.size()); }

    StereoBlock part(int start, int count) const { return {left.subspan(start, count), right.subspan(start, count)}; }

    void clear() const
    {
        std::ranges::fill(left, 0.0f);
        std::ranges::fill(right, 0.0f);
    }
};

} // namespace iconsequence
