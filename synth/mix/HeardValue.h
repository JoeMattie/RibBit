#pragma once

#include <algorithm>

namespace iconsequence {

/// So often a control moves that automation slides, counted from the start of the step.
inline constexpr int framesPerSlide = 64;

/// A setting as it is heard now, in the unit of the song. While automation slides it, it stands between whole numbers.
struct HeardValue {
    /// Always inside the range of the setting. A Cutoff or a Length of 0 would give infinity.
    float now = 0;

    /// Only for a small step from the value before, on a slide or at its end. It is reached within framesPerSlide, when
    /// the next one comes. Everything else takes 20 ms, or it would click: the first value of a slide, because the
    /// control may have stood elsewhere, and what comes with a note without Glide, a pattern that comes round, a jump
    /// or a new Play.
    /// Times cannot go quickly. Those of a delay, and the Gap and the echo times of a reverb, always fade in 20 ms, one
    /// after the other.
    bool slides = false;

    friend bool operator==(const HeardValue&, const HeardValue&) = default;
};

/// From 0 to 1.
constexpr HeardValue shareOf(HeardValue percent)
{
    return {percent.now / 100, percent.slides};
}

/// The lowest, for something that is not a number. `partsInOne` is how the song counts this setting.
template <typename Setting>
constexpr HeardValue withinRange(HeardValue value, float partsInOne = 1)
{
    const float lowest = static_cast<float>(Setting::lowest) / partsInOne;
    const float highest = static_cast<float>(Setting::highest) / partsInOne;
    return {std::min(std::max(lowest, value.now), highest), value.slides};
}

} // namespace iconsequence
