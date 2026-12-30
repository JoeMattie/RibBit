#include "core/model/StepLength.h"

#include <doctest/doctest.h>

#include <stdexcept>
#include <vector>

using namespace iconsequence;

TEST_CASE("the lengths go from a quarter of a step to 16 steps, with triplets and dotted times, each longer than before")
{
    std::vector<StepLength> expected{{1, 4}, {1, 3}, {1, 2}, {2, 3}, {3, 4}, StepLength{1}, {4, 3}, {3, 2}, StepLength{2},
        {8, 3}};
    for (int steps = 3; steps <= 16; ++steps)
        expected.emplace_back(steps);
    REQUIRE(StepLength::count == static_cast<int>(expected.size()));
    for (int place = 0; place < StepLength::count; ++place) {
        CAPTURE(place);
        const StepLength length = StepLength::at(place);
        CHECK(length == expected[static_cast<std::size_t>(place)]);
        CHECK(length.place() == place);
        CHECK(length.isWhole() == (length.inSteps() == static_cast<int>(length.inSteps())));
        CHECK((place == 0 || StepLength::at(place - 1) < length));
    }
    CHECK(StepLength::at(-5) == StepLength{1, 4});
    CHECK(StepLength::at(StepLength::count) == StepLength{16});
    CHECK_THROWS_AS(StepLength(1, 5), std::out_of_range);
    CHECK_THROWS_AS(StepLength(17), std::out_of_range);
    CHECK_THROWS_AS(StepLength(0), std::out_of_range);
}

TEST_CASE("for slow sweeps, the same list goes on with 32, 64 and 128 steps")
{
    using UpTo32 = StepLengthOf<stepLengthsUpTo32>;
    REQUIRE(UpTo32::count == StepLength::count + 1);
    for (int place = 0; place < StepLength::count; ++place)
        CHECK(UpTo32::at(place).twelfths() == StepLength::at(place).twelfths());
    CHECK(UpTo32::at(StepLength::count) == UpTo32{32});
    CHECK(UpTo32::longest() == UpTo32{32});

    using Longer = StepLengthOf<stepLengthsWithSweeps>;
    REQUIRE(Longer::count == StepLength::count + 3);
    for (int place = 0; place < StepLength::count; ++place)
        CHECK(Longer::at(place).twelfths() == StepLength::at(place).twelfths());
    CHECK(Longer::at(StepLength::count) == Longer{32});
    CHECK(Longer::at(StepLength::count + 1) == Longer{64});
    CHECK(Longer::longest() == Longer{128});
    CHECK(Longer::nearest(100) == Longer{128});
    CHECK(Longer{64}.of(5512.5) == 352800);
}

TEST_CASE("flanger step lengths go from a quarter step up to 64 steps, matching the prefix of sweeps")
{
    using UpTo64 = StepLengthOf<stepLengthsUpTo64>;
    using Sweeps = StepLengthOf<stepLengthsWithSweeps>;
    REQUIRE(UpTo64::count == StepLength::count + 2);
    for (int place = 0; place < UpTo64::count; ++place)
        CHECK(UpTo64::at(place).twelfths() == Sweeps::at(place).twelfths());
    CHECK(UpTo64::shortest() == UpTo64{1, 4});
    CHECK(UpTo64::at(StepLength::count) == UpTo64{32});
    CHECK(UpTo64::longest() == UpTo64{64});
    CHECK(UpTo64::nearest(128) == UpTo64{64});
}

TEST_CASE("a third is exact, so three of them are a step, and a whole number of steps is not rounded")
{
    CHECK(3 * StepLength{1, 3}.twelfths() == StepLength{1}.twelfths());
    CHECK(3 * StepLength{8, 3}.twelfths() == StepLength{8}.twelfths());
    CHECK(StepLength{1, 3}.of(5512.5) == 1837.5);
    CHECK(StepLength{4, 3}.of(6000) == 8000);
    constexpr double step = 44100 * 15 / 137.0;
    for (int steps = 1; steps <= 16; ++steps)
        CHECK(StepLength{steps}.of(step) == steps * step);
}

TEST_CASE("what is not in the list becomes the nearest length")
{
    for (int place = 0; place < StepLength::count; ++place)
        CHECK(StepLength::nearest(StepLength::at(place).inSteps()) == StepLength::at(place));
    CHECK(StepLength::nearest(0.33) == StepLength{1, 3});
    CHECK(StepLength::nearest(1.2) == StepLength{4, 3});
    CHECK(StepLength::nearest(7.4) == StepLength{7});
    CHECK(StepLength::nearest(7.5) == StepLength{8});
    CHECK(StepLength::nearest(-3) == StepLength{1, 4});
    CHECK(StepLength::nearest(1e9) == StepLength{16});
}
