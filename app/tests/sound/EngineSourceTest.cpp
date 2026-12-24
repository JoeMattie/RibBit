#include "app.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

namespace {
constexpr int blockFrames = 512;

struct Playing {
    Editor editor;
    LiveEngine engine;
    EngineSource source{engine};

    Playing()
    {
        engine.setSong(editor.snapshot());
        source.prepare(48000, blockFrames);
        engine.play(startOfSong(editor.song()));
    }

    void playSteps(int count)
    {
        std::vector<float> left(blockFrames), right(blockFrames);
        const auto target = engine.playhead().position.step + count;
        for (int block = 0; block < 10000 && engine.playhead().position.step < target; ++block)
            source.process(left.data(), right.data(), blockFrames);
    }
};
} // namespace

TEST_CASE("a song keeps playing when the next device has the same sample rate")
{
    Playing playing;
    playing.playSteps(5);
    const auto before = playing.engine.playhead();

    playing.source.prepare(48000, 128);
    playing.playSteps(1);
    CHECK(playing.engine.playhead().state == PlayState::playing);
    CHECK(playing.engine.playhead().position.step == before.position.step + 1);
}

TEST_CASE("a song carries on from the same step when the sample rate changes")
{
    Playing playing;
    playing.playSteps(5);
    const auto before = playing.engine.playhead();
    REQUIRE(before.position.step == 5);

    playing.source.prepare(44100, blockFrames);
    std::vector<float> left(blockFrames), right(blockFrames);
    playing.source.process(left.data(), right.data(), blockFrames);
    CHECK(playing.engine.playhead().state == PlayState::playing);
    CHECK(playing.engine.playhead().position == before.position);
}

TEST_CASE("a stopped song stays stopped when the device changes")
{
    Editor editor;
    LiveEngine engine;
    EngineSource source{engine};
    engine.setSong(editor.snapshot());
    source.prepare(48000, blockFrames);
    source.prepare(44100, blockFrames);

    std::vector<float> left(blockFrames), right(blockFrames);
    source.process(left.data(), right.data(), blockFrames);
    CHECK(engine.playhead().state == PlayState::stopped);
}
