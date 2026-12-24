#include "songfile/storage/Patience.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {

struct Rig {
    /// Tries to rename or delete a file that is held for so many more tries.
    DiskResult use(const char* file, int triesHeld)
    {
        waited = {};
        return patience.tryUntilFree(file, [&] { return triesHeld-- > 0 ? DiskResult::inUse : DiskResult::done; });
    }

    std::chrono::milliseconds waited{};
    Patience patience{[this](std::chrono::milliseconds time) { waited += time; }};
};

} // namespace

TEST_CASE("a file that is held for a moment is waited for, but not longer than two seconds")
{
    Rig rig;
    CHECK(rig.use("a", 0) == DiskResult::done);
    CHECK(rig.waited.count() == 0);
    CHECK(rig.use("a", 10) == DiskResult::done);
    CHECK(rig.waited.count() == 500);
    CHECK(rig.use("a", 1'000) == DiskResult::inUse);
    CHECK(rig.waited.count() < 2'000);
}
