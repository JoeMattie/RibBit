#include "mixer/SquashHistory.h"

#include <doctest/doctest.h>

#include <algorithm>

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::SquashHistory;

namespace {
using Pieces = std::vector<CompressedPiece>;

const SquashHistory::Clock::time_point beginning{};
const CompressedPiece loud{.before = 1, .squashed = 6, .after = 0.5f};
constexpr double noDelay = 0;

// How many of them stand at the right end, right after each other.
int countAtEnd(const SquashHistory& history, const CompressedPiece& piece)
{
    const auto& all = history.pieces();
    return static_cast<int>(std::find_if(all.rbegin(), all.rend(), [&](const auto& each) { return each != piece; }) -
                            all.rbegin());
}

bool isEmpty(const SquashHistory& history)
{
    return countAtEnd(history, {}) == static_cast<int>(SquashHistory::pieceCount);
}

// Each number is in `before` of one piece, and none comes twice.
Pieces numbered(int from, int count)
{
    Pieces all;
    for (int number = from; number < from + count; ++number)
        all.push_back({.before = static_cast<float>(number)});
    return all;
}
} // namespace

TEST_CASE("sound comes into the picture when it is heard, and runs on as fast as time goes by")
{
    SquashHistory history;
    CHECK_FALSE(history.update(Pieces(10, loud), beginning, 0.1));
    CHECK_FALSE(history.update(Pieces(10, loud), beginning + 51ms, 0.1));
    CHECK(isEmpty(history));
    CHECK(history.update({}, beginning + 102ms, 0.1));
    CHECK(countAtEnd(history, loud) == 10);
    CHECK(history.update({}, beginning + 153ms, 0.1));
    CHECK(countAtEnd(history, loud) == 20);
    CHECK_FALSE(history.update({}, beginning + 204ms, 0.1)); // The next sound may only be late.
    CHECK(countAtEnd(history, loud) == 20);
    CHECK(history.update({}, beginning + 257ms, 0.1));
    const int silent = countAtEnd(history, {});
    CHECK(silent == 10);
    CHECK(history.pieces()[SquashHistory::pieceCount - static_cast<size_t>(silent) - 20] == loud);
}

TEST_CASE("after the last sound the picture runs empty, and then nothing moves any more")
{
    SquashHistory history;
    REQUIRE(history.update(Pieces(100, loud), beginning + 1ms, noDelay));
    auto time = 0ms, lastMove = 0ms;
    while (time < 6000ms) {
        time += 50ms;
        if (history.update({}, beginning + time, noDelay))
            lastMove = time;
    }
    CHECK(lastMove > 3900ms);
    CHECK(lastMove < 4300ms);
    CHECK(isEmpty(history));
    CHECK_FALSE(history.loudest().has_value());
    CHECK(history.mostSquashed() == 0);
}

TEST_CASE("each piece is there once and in its order, whatever the size of the blocks that the sound comes in")
{
    for (const auto block : {1ms, 10ms, 43ms, 85ms}) {
        CAPTURE(block.count());
        SquashHistory history;
        int made = 0;
        auto nextBlock = 0ms;
        for (auto time = 0ms; time < 6000ms; time += 50ms) {
            const int before = made;
            for (; nextBlock <= time; nextBlock += block)
                made = static_cast<int>(nextBlock.count()) * WatchedCompressor::piecesPerSecond / 1000;
            history.update(numbered(before + 1, made - before), beginning + time, 0.03);
        }
        const auto& shown = history.pieces();
        CHECK(std::ranges::adjacent_find(shown, [](const auto& one, const auto& next) {
                  return next.before != one.before + 1;
              }) == shown.end());
        CHECK(static_cast<int>(shown.back().before) >= made - 40); // It is not far behind either.
    }
}

TEST_CASE("a picture that was not drawn for a while goes on with the newest sound")
{
    SquashHistory history;
    history.update(numbered(1, 10), beginning, noDelay);
    history.update(numbered(1000, 256), beginning + 5s, noDelay);
    CHECK(history.pieces().back().before >= 1235);
}

TEST_CASE("the picture does not fall behind when the sound device is faster than the clock")
{
    SquashHistory history;
    int made = 0;
    for (auto time = 0ms; time < 20s; time += 50ms) {
        constexpr int each = 11; // And not 10, as there are in 50 ms.
        history.update(numbered(made + 1, each), beginning + time, noDelay);
        made += each;
    }
    CHECK(static_cast<int>(history.pieces().back().before) >= made - 20);
}

TEST_CASE("the numbers are the squashing of the moment, the most of the last second, and the loudest that can be seen")
{
    SquashHistory history;
    const CompressedPiece kick{.before = 1, .squashed = 9, .after = 0.5f},
        bass{.before = 0.1f, .squashed = 2, .after = 0.25f};
    history.update(Pieces(60, kick), beginning, noDelay);
    history.update(Pieces(100, bass), beginning + 500ms, noDelay);
    CHECK(history.squashedNow() == 2);
    CHECK(history.mostSquashed() == 9);
    history.update(Pieces(160, bass), beginning + 1300ms, noDelay);
    CHECK(history.mostSquashed() == 2);
    const auto loudest = history.loudest();
    REQUIRE(loudest.has_value());
    CHECK(loudest->before == doctest::Approx(0));
    CHECK(loudest->after == doctest::Approx(-6.02).epsilon(0.01));
}

TEST_CASE("the compressor reports audible output even when Bass cut leaves the detector below the plot")
{
    SquashHistory history;
    CHECK(history.update(Pieces(60, {.before = 0.001f, .after = 0.5f}), beginning, noDelay));
    const auto loudest = history.loudest();
    REQUIRE(loudest.has_value());
    CHECK(loudest->after == doctest::Approx(-6.02).epsilon(0.01));
}

TEST_CASE("for another compressor the picture begins empty, also without what was still waiting")
{
    SquashHistory history;
    history.update(Pieces(100, loud), beginning, noDelay);
    history.update(Pieces(100, loud), beginning + 50ms, 0.2);
    REQUIRE_FALSE(isEmpty(history));
    history.clear();
    CHECK(isEmpty(history));
    CHECK_FALSE(history.update({}, beginning + 300ms, noDelay));
    CHECK_FALSE(history.update({}, beginning + 350ms, noDelay));
    CHECK(isEmpty(history));
}
