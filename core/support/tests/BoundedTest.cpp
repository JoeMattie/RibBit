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

TEST_CASE("a bounded number may be too large for 16 bits")
{
    using Large = iconsequence::Bounded<struct LargeTag, 1, 999'999>;
    CHECK(Large(999'999).value() == 999'999);
    CHECK(Large::clamped(5'000'000).value() == 999'999);
    CHECK(Large::from(0) == std::nullopt);
}
