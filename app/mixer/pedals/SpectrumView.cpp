#include "SpectrumView.h"

#include <algorithm>

namespace iconsequence::mixer {

PointScreen::Points spectrumView(const FallingBars::Picture& picture)
{
    constexpr int fromBarToBar = PointScreen::columns / FallingBars::count, widthOfBar = fromBarToBar - 1;
    constexpr int lightOfBar = 2, lightOfDot = 3;
    static_assert(FallingBars::highest + 1 == PointScreen::rows);

    PointScreen::Points points{};
    for (int number = 0; number < FallingBars::count; ++number) {
        const auto light = [&](int rowsBelow, int strength) {
            const int row = PointScreen::rows - 1 - rowsBelow;
            const auto first = points.begin() + row * PointScreen::columns + number * fromBarToBar;
            std::fill(first, first + widthOfBar, strength);
        };
        for (int row = 0; row < picture.bars[static_cast<size_t>(number)]; ++row)
            light(row, lightOfBar);
        if (const int below = picture.dots[static_cast<size_t>(number)]; below > 0)
            light(below, lightOfDot);
    }
    return points;
}

} // namespace iconsequence::mixer
