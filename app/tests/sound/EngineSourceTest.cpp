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

    void playOneBlock()
    {
        std::vector<float> left(blockFrames), right(blockFrames);
        source.process(left.data(), right.data(), blockFrames);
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

TEST_CASE("a song carries on with the next step when the sample rate changes")
{
    Playing playing;
    playing.playSteps(5);
    const auto before = playing.engine.playhead();
    REQUIRE(before.position.step == 5);

    playing.source.prepare(44100, blockFrames);
    playing.playOneBlock();
    CHECK(playing.engine.playhead().state == PlayState::playing);
    CHECK(playing.engine.playhead().position.step == 6);

    // Some systems start two devices in a row before any sound is asked for.
    playing.source.prepare(48000, blockFrames);
    playing.source.prepare(44100, blockFrames);
    playing.playOneBlock();
    CHECK(playing.engine.playhead().position.step == 7);
}

TEST_CASE("a Stop just before the sample rate changes still stops the song")
{
    Playing playing;
    playing.playSteps(5);
    playing.engine.stop();
    playing.source.prepare(44100, blockFrames);
    playing.playOneBlock();
    CHECK(playing.engine.playhead().state == PlayState::stopped);
}

TEST_CASE("a jump just before the sample rate changes still lands on its step")
{
    Playing playing;
    playing.playSteps(5);
    auto target = playing.engine.playhead().position;
    target.step = 11;

    SUBCASE("when it starts again from there at once")
    {
        playing.engine.play(target);
    }
    SUBCASE("when it waits for the step to end")
    {
        playing.engine.jumpTo(target);
    }
    SUBCASE("when the engine knows of it already")
    {
        playing.engine.jumpTo(target);
        playing.playOneBlock();
        REQUIRE(playing.engine.playhead().position.step == 5);
    }
    playing.source.prepare(44100, blockFrames);
    playing.playOneBlock();
    CHECK(playing.engine.playhead().state == PlayState::playing);
    CHECK(playing.engine.playhead().position == target);
}

TEST_CASE("Play pressed before there is any sound device starts the song with the first one")
{
    Editor editor;
    LiveEngine engine;
    EngineSource source{engine};
    engine.setSong(editor.snapshot());
    engine.play(startOfSong(editor.song()));
    source.prepare(48000, blockFrames);

    std::vector<float> left(blockFrames), right(blockFrames);
    source.process(left.data(), right.data(), blockFrames);
    CHECK(engine.playhead().state == PlayState::playing);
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
