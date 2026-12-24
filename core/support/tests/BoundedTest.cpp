#include "core/support/Bounded.h"

#include <doctest/doctest.h>

using Percent = iconsequence::Bounded<struct PercentTag, 0, 100>;

TEST_CASE("a bounded number never leaves its range")
{
    CHECK(Percent::from(101) == std::nullopt);
    CHECK(Percent::from(-1) == std::nullopt);
    CHECK(Percent::from(100)->value() == 100);
    CHECK(Percent::clamped(500).value() == 100);
    CHECK(Percent::clamped(-500).value() == 0);
    CHECK_THROWS_AS(Percent(101), std::out_of_range);
}
