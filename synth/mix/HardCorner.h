#pragma once

namespace iconsequence {

/// Cuts a sound off at 1 and at -1, like a transistor that is driven much too hard. In between it goes straight, but
/// there can be a gap around 0. Nothing comes out for what lies in the gap, and the rest moves in by its width.
///
/// A corner makes tones far above the sample rate, which would come back as tones that do not belong to the note. So
/// what comes out is not for one moment. It is an average over the last three of them, in which every value counts that
/// lies between these. How often each one comes up there makes a triangle, from the lowest of the three to the highest,
/// with its top at the one between them.
class HardCorner {
public:
    static float of(float one, float two, float three, float gapAbove, float gapBelow)
    {
        const Triangle values(one, two, three);
        const float above = values.over(gapAbove) - values.over(gapAbove + 1);
        const float below = values.over(-gapBelow - 1) - values.over(-gapBelow); // 1 as long as nothing lies there.
        return above + below - 1;
    }

private:
    struct Triangle {
        Triangle(float one, float two, float three)
        {
            const float lower = one < two ? one : two;
            const float upper = one < two ? two : one;
            const float lowerOfLast = upper < three ? upper : three;
            lowest = lower < three ? lower : three;
            highest = upper < three ? three : upper;
            top = lower < lowerOfLast ? lowerOfLast : lower;
            middle = (one + two + three) * third;
            const float width = highest - lowest;
            rise = third / (width * (highest - top) + nothing);
            fall = third / (width * (top - lowest) + nothing);
        }

        /// How far its values go beyond `edge` on average. Those below it count as 0.
        float over(float edge) const
        {
            const float up = highest - edge > 0 ? highest - edge : 0;
            const float down = edge - lowest > 0 ? edge - lowest : 0;
            return edge < top ? middle - edge + down * down * down * fall : up * up * up * rise;
        }

        static constexpr float third = 1.0f / 3;
        static constexpr float nothing = 1e-20f; // The three can be the same. Then nothing is divided by nothing.

        float lowest;
        float highest;
        float top;
        float middle;
        float rise;
        float fall;
    };
};

} // namespace iconsequence
