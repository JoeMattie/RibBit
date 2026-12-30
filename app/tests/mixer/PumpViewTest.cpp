// What the screen of a pumper shows of its sound, point by point.

#include "mixer/pedals/PumpView.h"

#include <doctest/doctest.h>

#include <algorithm>

using namespace iconsequence;
using mixer::HeardRound;
using mixer::PointScreen;

namespace {
constexpr int beat = 12, nextBeat = 60;

struct Seen {
    explicit Seen(const Pumper& pumper, const HeardRound::Picture& round = {}) : points(mixer::pumpView(pumper, round))
    {
    }
    int at(int column, int row) const { return points[static_cast<size_t>(row * PointScreen::columns + column)]; }
    int count(int light) const { return static_cast<int>(std::ranges::count(points, light)); }
    // The highest row of the line, without the marks at the top.
    int line(int column) const
    {
        for (int row = 3; row < PointScreen::rows; ++row)
            if (at(column, row) == 3)
                return row;
        return -1;
    }

    PointScreen::Points points;
};

HeardRound::Picture asLoudEverywhere()
{
    HeardRound::Picture round;
    round.loudness.fill(1);
    return round;
}

// Down for a while around the beat, so that it can be seen.
constexpr Pumper wide{.depth = PumperDepth{100}, .hold = PumperHold{20}, .release = PumperRelease{30}};
} // namespace

TEST_CASE("the line of the pump view goes down at both marks of the beat, and there is nothing else without a sound")
{
    const Seen seen{wide};
    for (const int mark : {beat, nextBeat}) {
        CAPTURE(mark);
        CHECK(seen.at(mark - 1, 0) == 3);
        CHECK(seen.at(mark, 0) == 3);
        CHECK(seen.at(mark + 1, 0) == 3);
        CHECK(seen.at(mark - 1, 1) == 0);
        CHECK(seen.at(mark, 1) == 3);
        CHECK(seen.at(mark, 7) == 1); // The faint points below.
        CHECK(seen.at(mark, 8) == 0);
        CHECK(seen.at(mark, 19) == 3);
        CHECK(seen.line(mark + 8) == 19);
    }
    CHECK(seen.line(beat + 26) == 3);
    CHECK(seen.line(beat - 3) == 3);
    CHECK(seen.count(2) == 0);
    CHECK(seen.count(1) == 2 * 5); // On its way down, the line covers the others.
    for (int column = 0; column < PointScreen::columns; ++column)
        CHECK(seen.line(column) >= 3);
    CHECK(Seen{{.depth = PumperDepth{0}}}.line(beat) == 3);
    CHECK(Seen{{.depth = PumperDepth{50}, .hold = PumperHold{20}}}.line(beat + 3) == 11);
}

TEST_CASE("the line of the pump view has no gap where it is steep")
{
    for (const auto& pumper : {Pumper{}, Pumper{.depth = PumperDepth{100}, .attack = PumperAttack{0}}, wide}) {
        const Seen seen{pumper};
        for (int column = 1; column < PointScreen::columns; ++column) {
            CAPTURE(column);
            bool meets = false;
            for (int row = 3; row < PointScreen::rows; ++row)
                for (int beside = std::max(3, row - 1); beside <= std::min(PointScreen::rows - 1, row + 1); ++beside)
                    meets = meets || (seen.at(column, row) == 3 && seen.at(column - 1, beside) == 3);
            CHECK(meets);
        }
    }
}

TEST_CASE("the sound in the pump view is faint where the pumping takes it away, and Shift makes other parts bright")
{
    auto round = asLoudEverywhere();
    const auto withSound = [&](Pumper pumper) { return Seen{pumper, round}; };
    const Seen seen = withSound(wide);
    CHECK(seen.at(beat + 5, 5) == 1);
    CHECK(seen.at(beat + 5, 18) == 1);
    CHECK(seen.at(beat + 30, 5) == 2);
    CHECK(seen.at(beat + 30, 19) == 2);

    auto shifted = wide;
    shifted.shift = PumperShift{50};
    const Seen after = withSound(shifted);
    CHECK(after.at(beat + 5, 5) == 2); // What was buried can be heard.
    CHECK(after.at(beat + 30, 5) == 1);
    CHECK(after.at(beat, 0) == 3); // The marks stay.
    CHECK(after.at(beat + 24, 19) == 3);

    round.loudness.fill(0);
    round.loudness[30] = 0.4f; // One point is one bar.
    const Seen one = withSound(wide);
    CHECK(one.count(2) == 7);
    CHECK(one.at(beat + 30, 13) == 2);
    CHECK(one.at(beat + 30, 12) == 0);
    round.loudness[30] = 0;
    round.loudness[40] = 1; // A piece of the round before is at the left.
    CHECK(withSound(wide).count(2) == 2 * 16); // One point of each bar is on the line.
}

TEST_CASE("the box in the pump view rides on the line from one mark to the next, with a dark edge")
{
    auto round = asLoudEverywhere();
    const auto boxAt = [&](float share, const Pumper& pumper) {
        round.share = share;
        return Seen{pumper, round};
    };
    const Seen above = boxAt(0.6f, wide); // Point 28, where all goes through.
    for (int column = beat + 27; column <= beat + 29; ++column)
        for (int row = 2; row <= 4; ++row)
            CHECK(above.at(column, row) == 3);
    for (int row = 2; row <= 5; ++row) {
        CHECK(above.at(beat + 26, row) == 0);
        CHECK(above.at(beat + 30, row) == 0);
    }
    CHECK(above.at(beat + 28, 5) == 0);
    CHECK(above.at(beat + 28, 6) == 2);

    const Seen below = boxAt(0, wide);
    CHECK(below.at(beat, 17) == 3);
    CHECK(below.at(beat, 19) == 3); // It never goes over the edge.
    CHECK(below.at(beat, 16) == 0);
    CHECK(boxAt(0.9999f, wide).at(nextBeat, 17) != 0);
    CHECK(boxAt(0.9999f, wide).at(nextBeat - 5, 2) == 0);
}

TEST_CASE("the pump view reflects a custom curve accurately, including double dips, Depth, and Shift")
{
    const Pumper custom{.depth = PumperDepth{100}, .customCurve = doublePumperCurve()};
    const Seen seen{custom};
    // Double curve: 0% -> 8% (low), 36% -> 86% (high), 56% -> 35% (second dip), 76% -> 94% (high).
    // At column `beat`, PumpView draws a vertical connecting drop from 96% to 8%, so `beat + 1` sits at the dip floor.
    const int col0 = beat + 1;
    const int col36 = beat + 17; // ~36% of 48 points
    const int col56 = beat + 27; // ~56% of 48 points
    const int col76 = beat + 36; // ~76% of 48 points
    CHECK(seen.line(col0) > 15);
    CHECK(seen.line(col36) < 8);
    CHECK(seen.line(col56) > 11);
    CHECK(seen.line(col76) < 6);
    CHECK(seen.line(col56) > seen.line(col36) + 4);
    CHECK(seen.line(col56) > seen.line(col76) + 5);

    // Depth 0% keeps the line flat at the top even with a custom curve.
    CHECK(Seen{Pumper{.depth = PumperDepth{0}, .customCurve = doublePumperCurve()}}.line(col0) == 3);

    // Shift +50% moves the 0% dip half a round later (to column beat + 25).
    const Seen shifted{Pumper{.depth = PumperDepth{100}, .shift = PumperShift{50}, .customCurve = doublePumperCurve()}};
    CHECK(shifted.line(beat + 3) < seen.line(beat + 3) - 2); // No longer at the 0% dip floor.
    CHECK(shifted.line(beat + 25) > 15);                     // The 0% dip now lands at 50% of the round.
}
