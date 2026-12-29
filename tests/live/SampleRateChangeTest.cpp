// The sound device can change its sample rate at any time. The song then goes on at the new rate: the step
// that plays starts again, and nothing else is lost.

#include "tests/live/Performer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <random>
#include <vector>

using namespace iconsequence;

namespace {

std::vector<float> listen(LiveEngine& engine, int frames)
{
    std::vector<float> left(static_cast<std::size_t>(frames));
    std::vector<float> right(left.size());
    for (int start = 0; start < frames; start += 480)
        engine.process(left.data() + start, right.data() + start, std::min(480, frames - start));
    return left;
}

std::unique_ptr<LiveEngine> engineWith(const Song& song, double sampleRate, PlayOptions options)
{
    auto engine = std::make_unique<LiveEngine>();
    engine->prepare(sampleRate, 480);
    engine->setSong(std::make_shared<const Song>(song));
    engine->setOptions(options);
    return engine;
}

} // namespace

TEST_CASE("after a change of sample rate the song goes on as a new engine would from the same step")
{
    float loudest = 0; // A few of the songs have an EQ that leaves hardly anything.
    for (unsigned seed = 31; seed <= 33; ++seed)
        for (const bool loopPattern : {false, true}) {
            CAPTURE(seed);
            CAPTURE(loopPattern);
            std::mt19937 dice(seed);
            const Song song = randomSong(dice);
            const auto changed = engineWith(song, 44100, {.loopPattern = loopPattern});
            changed->play(startOfSong(song));
            listen(*changed, 10000 + static_cast<int>(dice() % 100000));
            const Playhead before = changed->playhead();
            REQUIRE(before.state == PlayState::playing);

            changed->prepare(96000, 480);
            CHECK(changed->playhead().state == PlayState::playing);
            CHECK(changed->playhead().position == before.position);

            const auto fresh = engineWith(song, 96000, {.loopPattern = loopPattern});
            fresh->play(before.position);
            const std::vector<float> wanted = listen(*fresh, 60000);
            loudest = std::max(loudest, *std::ranges::max_element(wanted));
            CHECK(listen(*changed, 60000) == wanted);
        }
    CHECK(loudest > 0.001f);
}

TEST_CASE("a change of sample rate while stopped starts nothing")
{
    std::mt19937 dice(41);
    const Song song = randomSong(dice);
    const auto engine = engineWith(song, 44100, {});
    engine->play(startOfSong(song));
    listen(*engine, 20000);
    engine->stop();
    listen(*engine, 480);
    engine->prepare(48000, 480);
    const std::vector<float> after = listen(*engine, 48000);
    CHECK(std::ranges::all_of(after, [](float sample) { return sample == 0; }));
    CHECK(engine->playhead().state == PlayState::stopped);
}
