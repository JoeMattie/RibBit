#include "NoteTiming.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

namespace {

// Notes at 5, 105, 205 and so on, in a recording that ends at 1000.
constexpr double apart = 100;
constexpr std::int64_t frameCount = 1000;

std::vector<std::int64_t> steadyNotes()
{
    std::vector<std::int64_t> starts;
    for (std::int64_t start = 5; start < frameCount; start += 100)
        starts.push_back(start);
    return starts;
}

NoteTiming timed(const std::vector<std::int64_t>& starts)
{
    return timeNotes(starts, frameCount, apart);
}

} // namespace

TEST_CASE("steady notes are good, wherever the recording begins")
{
    auto starts = steadyNotes();
    CHECK(timed(starts).isGood());
    CHECK(timed(starts).expected == 10);

    for (auto& start : starts)
        start += 60;
    CHECK(timed(starts).isGood());
}

TEST_CASE("silence is never good")
{
    CHECK(timed({}).expected == 10);
    CHECK_FALSE(timed({}).isGood());
    CHECK_FALSE(timeNotes({}, 50, apart).isGood());
}

TEST_CASE("one missing note is noticed anywhere")
{
    for (const std::size_t missing : {std::size_t{0}, std::size_t{4}, std::size_t{9}}) {
        CAPTURE(missing);
        auto starts = steadyNotes();
        starts.erase(starts.begin() + static_cast<std::ptrdiff_t>(missing));
        CHECK(timed(starts).expected == 10);
        CHECK_FALSE(timed(starts).isGood());
    }
}

TEST_CASE("a note too many or out of place is noticed")
{
    auto extra = steadyNotes();
    extra.insert(extra.begin() + 3, 250);
    CHECK_FALSE(timed(extra).isGood());

    auto moved = steadyNotes();
    moved[6] += 2;
    CHECK(timed(moved).worstError == doctest::Approx(2));
    CHECK_FALSE(timed(moved).isGood());
}
