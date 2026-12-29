#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

namespace iconsequence {

inline float loudestSample(std::span<const float> samples)
{
    float loudest = 0;
    for (const float sample : samples)
        loudest = std::max(loudest, std::abs(sample));
    return loudest;
}

struct LoudnessOfSides {
    float left = 0;
    float right = 0;

    friend bool operator==(const LoudnessOfSides&, const LoudnessOfSides&) = default;
    friend LoudnessOfSides operator/(LoudnessOfSides loudness, float level)
    {
        return {loudness.left / level, loudness.right / level};
    }
};

/// A stretch of stereo sound held somewhere else. Both sides are the same length.
struct StereoBlock {
    std::span<float> left;
    std::span<float> right;

    int frames() const { return static_cast<int>(left.size()); }

    StereoBlock part(int start, int count) const
    {
        const auto from = static_cast<std::size_t>(start);
        const auto length = static_cast<std::size_t>(count);
        return {left.subspan(from, length), right.subspan(from, length)};
    }

    void clear() const
    {
        std::ranges::fill(left, 0.0f);
        std::ranges::fill(right, 0.0f);
    }

    /// Of both sides, as loudestSample().
    float loudest() const { return std::max(loudestSample(left), loudestSample(right)); }
    LoudnessOfSides loudestOfSides() const { return {loudestSample(left), loudestSample(right)}; }
};

} // namespace iconsequence
