#pragma once

namespace iconsequence {

/// So often a control moves that automation slides, counted from the start of the step.
inline constexpr int framesPerSlide = 64;

/// A setting as it is heard now, in the unit of the song. While automation slides it, it stands between whole numbers.
struct HeardValue {
    float now = 0;
    bool slides = false; ///< Another value comes after framesPerSlide, so this one has to be reached by then.

    friend bool operator==(const HeardValue&, const HeardValue&) = default;
};

/// From 0 to 1.
constexpr HeardValue shareOf(HeardValue percent)
{
    return {percent.now / 100, percent.slides};
}

} // namespace iconsequence
