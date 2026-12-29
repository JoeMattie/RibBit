#include "export/render/NoTinyNumbers.h"

#include <doctest/doctest.h>

#include <limits>

using namespace iconsequence;

namespace {

/// The compiler must not work this out beforehand, because it does not know how the processor will calculate.
float halfOfTheSmallest()
{
    volatile float smallest = std::numeric_limits<float>::min();
    volatile float half = smallest / 2;
    return half;
}

} // namespace

TEST_CASE("numbers that are too small for their type count as 0 only as long as that is wanted")
{
    REQUIRE(halfOfTheSmallest() > 0);
    {
        const NoTinyNumbers wanted;
        CHECK(halfOfTheSmallest() == 0);
        {
            const NoTinyNumbers inside;
            CHECK(halfOfTheSmallest() == 0);
        }
        CHECK(halfOfTheSmallest() == 0);
    }
    CHECK(halfOfTheSmallest() > 0);
}
