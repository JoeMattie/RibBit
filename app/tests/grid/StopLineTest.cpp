#include "grid/StopLines.h"

#include <doctest/doctest.h>

#include <initializer_list>
#include <vector>

using namespace iconsequence;
using grid::StopLine;
using grid::stopLines;

namespace {
constexpr int track = 3;
const Note bass{.pitch = Pitch{50}, .instrument = InstrumentNumber{4}};
const Note lead{.pitch = Pitch{90}, .instrument = InstrumentNumber{7}};

struct InStep {
    int step;
    Slot slot;
};

SlotGrid onOneTrack(std::initializer_list<InStep> slots)
{
    SlotGrid grid;
    for (const auto& [step, slot] : slots)
        grid.at({track, step}) = slot;
    return grid;
}

StopLine line(int from, int to, const Note& note)
{
    return {{track, from}, {track, to}, note.pitch, note.instrument};
}
} // namespace

// They tell which note a stop ends. Nothing draws them.
TEST_CASE("a line runs from the last note before a stop to that stop")
{
    const auto glide = Note{.pitch = Pitch{64}, .instrument = InstrumentNumber{2}, .glide = true};
    CHECK(stopLines(onOneTrack({{2, bass}, {9, Stop{}}})) == std::vector{line(2, 9, bass)});
    CHECK(stopLines(onOneTrack({{2, bass}, {3, Stop{}}})) == std::vector{line(2, 3, bass)});
    CHECK(stopLines(onOneTrack({{0, bass}, {31, Stop{}}})) == std::vector{line(0, 31, bass)});
    CHECK(stopLines(onOneTrack({{2, bass}, {5, lead}, {9, Stop{}}})) == std::vector{line(5, 9, lead)});
    CHECK(stopLines(onOneTrack({{2, bass}, {5, glide}, {9, Stop{}}})) == std::vector{line(5, 9, glide)});
    CHECK(stopLines(onOneTrack({{2, bass}, {4, Stop{}}, {5, lead}, {9, Stop{}}})) ==
          std::vector{line(2, 4, bass), line(5, 9, lead)});
}

TEST_CASE("a note without a stop has no line, and a stop without a note has none either")
{
    CHECK(stopLines(SlotGrid{}).empty());
    CHECK(stopLines(onOneTrack({{2, bass}, {5, lead}})).empty());
    CHECK(stopLines(onOneTrack({{4, Stop{}}, {5, lead}})).empty());
    CHECK(stopLines(onOneTrack({{2, bass}, {4, Stop{}}, {6, Stop{}}})) == std::vector{line(2, 4, bass)});

    auto pattern = onOneTrack({{2, bass}});
    pattern.at({track + 1, 6}) = Stop{};
    CHECK(stopLines(pattern).empty());
}

TEST_CASE("no line crosses the end of the pattern")
{
    for (const auto trackWithTheEnd : {track, 0, 7}) {
        CAPTURE(trackWithTheEnd);
        auto pattern = onOneTrack({{2, bass}, {4, Stop{}}, {5, lead}, {9, Stop{}}, {12, bass}, {15, Stop{}}});
        pattern.at({trackWithTheEnd, 7}) = PatternBreak{};
        CHECK(stopLines(pattern) == std::vector{line(2, 4, bass), line(12, 15, bass)});
    }

    // The second END is not the end of the pattern, but it lies in the way, on whatever track.
    for (const auto trackWithTheSecond : {track, 0, 7}) {
        CAPTURE(trackWithTheSecond);
        auto pattern = onOneTrack({{8, bass}, {16, Stop{}}, {18, lead}, {20, Stop{}}});
        pattern.at({9, 4}) = PatternBreak{};
        pattern.at({trackWithTheSecond, 12}) = PatternBreak{};
        CHECK(stopLines(pattern) == std::vector{line(18, 20, lead)});
    }

    auto noteAndEndTogether = onOneTrack({{5, lead}, {9, Stop{}}});
    noteAndEndTogether.at({0, 5}) = PatternBreak{};
    CHECK(stopLines(noteAndEndTogether) == std::vector{line(5, 9, lead)}); // Both after the end.
    auto stopAndEndTogether = onOneTrack({{5, lead}, {9, Stop{}}});
    stopAndEndTogether.at({0, 9}) = PatternBreak{};
    CHECK(stopLines(stopAndEndTogether).empty());
}
