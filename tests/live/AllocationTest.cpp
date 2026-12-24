// The sound thread never asks for memory, whatever somebody does in the app.

#include "tests/live/Performer.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <new>
#include <utility>
#include <vector>

using namespace iconsequence;

TEST_CASE("the counter sees memory that is asked for")
{
    const std::size_t before = allocationsOnThisThread();
    ::operator delete(::operator new(100)); // Called by name, so that the compiler may not leave it out.
    CHECK(allocationsOnThisThread() == before + 1);
}

TEST_CASE("playing never allocates, with any edit, command and block size")
{
    constexpr int promisedFrames = 256;
    constexpr int mostFrames = 20000; // The promise is only a hint, so far larger blocks must work too.
    std::vector<float> left(mostFrames);
    std::vector<float> right(mostFrames);
    for (const double sampleRate : {44100.0, 192000.0})
        for (unsigned seed = 1; seed <= 3; ++seed) {
            CAPTURE(sampleRate);
            CAPTURE(seed);
            LiveEngine engine;
            engine.prepare(sampleRate, promisedFrames);
            Performer performer(engine, seed, [](Song song) { return std::make_shared<const Song>(std::move(song)); });
            REQUIRE(engine.play(startOfSong(performer.song())));
            std::size_t allocations = 0;
            float loudest = 0;
            for (int block = 0; block < 300; ++block) {
                for (int action = block % 7; action > 0; --action)
                    REQUIRE(performer.act());
                const int frames = block % 50 == 0 ? mostFrames : 1 + block * 37 % promisedFrames;
                const std::size_t before = allocationsOnThisThread();
                engine.process(left.data(), right.data(), frames);
                allocations += allocationsOnThisThread() - before;
                loudest = std::max(loudest, *std::max_element(left.begin(), left.begin() + frames));
            }
            CHECK(allocations == 0);
            CHECK(loudest > 0);
        }
}
