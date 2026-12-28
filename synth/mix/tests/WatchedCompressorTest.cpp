#include "synth/mix/WatchedCompressor.h"

#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int framesInPiece = 240; // At 48 kHz.

void addPiece(WatchedCompressor& watched, const CompressedPiece& loudestFrame)
{
    for (int frame = 0; frame < framesInPiece; ++frame)
        watched.add(frame == 100 ? loudestFrame : CompressedPiece{});
}

struct Watched : WatchedCompressor {
    Watched()
    {
        prepare(48000);
        watch(3);
        REQUIRE(isWatched(3));
    }
};

} // namespace

TEST_CASE("a picture gets the most of each piece, in the order in which they came, and each only once")
{
    Watched watched;
    CHECK(watched.takeNew().empty());
    for (int frame = 0; frame < framesInPiece; ++frame)
        watched.add({.before = frame == 3 ? 0.9f : 0.1f, .squashed = frame == 70 ? 6.0f : 2.0f, .after = 0.5f});
    addPiece(watched, {0.25f, 1, 0.2f});
    watched.add({1, 9, 1}); // Of a piece that has only begun.
    CHECK(watched.takeNew() == std::vector<CompressedPiece>{{0.9f, 6, 0.5f}, {0.25f, 1, 0.2f}});
    CHECK(watched.takeNew().empty());
    watched.addSilence(framesInPiece);
    CHECK(watched.takeNew() == std::vector<CompressedPiece>{{1, 9, 1}});
}

TEST_CASE("a piece is as long at every sample rate")
{
    WatchedCompressor watched;
    for (const int rate : {44100, 48000, 96000, 192000}) {
        CAPTURE(rate);
        watched.prepare(rate);
        watched.watch(0);
        REQUIRE(watched.isWatched(0));
        watched.addSilence(static_cast<std::size_t>(rate));
        CHECK(std::abs(static_cast<int>(watched.takeNew().size()) - WatchedCompressor::piecesPerSecond) <= 1);
    }
}

TEST_CASE("a reader that is late gets the newest pieces, also when the memory has begun anew many times")
{
    Watched watched;
    constexpr int all = 5000;
    for (int number = 1; number <= all; ++number)
        addPiece(watched, {static_cast<float>(number), 0, 0});
    const auto newest = watched.takeNew();
    REQUIRE(newest.size() >= WatchedCompressor::piecesPerSecond);
    bool isInOrder = true;
    int number = all - static_cast<int>(newest.size());
    for (const CompressedPiece& piece : newest)
        isInOrder = isInOrder && piece.before == static_cast<float>(++number);
    CHECK(isInOrder);
}

TEST_CASE("what came before a compressor is watched does not show, also not the piece that had begun")
{
    Watched watched;
    addPiece(watched, {1, 9, 1});
    watched.add({1, 9, 1});
    watched.watch(3);
    CHECK(watched.takeNew().empty());
    CHECK(watched.isWatched(3));
    addPiece(watched, {0.5f, 2, 0.4f});
    CHECK(watched.takeNew() == std::vector<CompressedPiece>{{0.5f, 2, 0.4f}});
}

TEST_CASE("one compressor is watched at a time, and none at first")
{
    WatchedCompressor watched;
    CHECK_FALSE(watched.place().has_value());
    CHECK_FALSE(watched.isWatched(0));
    for (const int place : {0, 7, 1}) {
        watched.watch(place);
        CHECK(watched.place() == place);
        for (int other = 0; other < 8; ++other)
            CHECK(watched.isWatched(static_cast<std::size_t>(other)) == (other == place));
    }
    watched.watch(std::nullopt);
    CHECK_FALSE(watched.place().has_value());
    for (int place = 0; place < 8; ++place)
        CHECK_FALSE(watched.isWatched(static_cast<std::size_t>(place)));
}

TEST_CASE("a broken sample does not get into the picture")
{
    Watched watched;
    constexpr float broken = std::numeric_limits<float>::quiet_NaN();
    for (int frame = 0; frame < framesInPiece; ++frame)
        watched.add({broken, broken, broken});
    CHECK(watched.takeNew() == std::vector<CompressedPiece>{{}});
}
