#include "app.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

namespace {
constexpr int blockFrames = 512;

struct Playing {
    Editor editor;
    LiveEngine engine;
    juce::PropertySet settings;
    ListeningVolume volume{settings};
    EngineSource source{engine, volume};

    Playing()
    {
        engine.setSong(editor.snapshot());
        source.prepare(48000, blockFrames);
        engine.play(startOfSong(editor.song()));
    }

    bool isPlaying() const { return engine.playhead().state == PlayState::playing; }
    int step() const { return engine.playhead().position.step; }

    PlayPosition at(int step) const
    {
        auto position = engine.playhead().position;
        position.step = step;
        return position;
    }

    void playOneBlock() { playFrames(blockFrames); }

    // A step takes an eighth of a second at the first tempo of a new song.
    void playPartOfStep(double steps) { playFrames(static_cast<int>(steps * 44100 / 8)); }

    void playFrames(int count)
    {
        std::vector<float> left(static_cast<size_t>(count)), right(static_cast<size_t>(count));
        source.process(left.data(), right.data(), count, SoundSource::Clock::now());
    }

    void playSteps(int count)
    {
        std::vector<float> left(blockFrames), right(blockFrames);
        const auto target = engine.playhead().position.step + count;
        for (int block = 0; block < 10000 && engine.playhead().position.step < target; ++block)
            source.process(left.data(), right.data(), blockFrames, SoundSource::Clock::now());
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
    REQUIRE(playing.step() == 5);

    playing.source.prepare(44100, blockFrames);
    playing.playOneBlock();
    CHECK(playing.isPlaying());
    CHECK(playing.step() == 5);

    // Some systems start two devices in a row before any sound is asked for.
    playing.source.prepare(48000, blockFrames);
    playing.source.prepare(44100, blockFrames);
    playing.playOneBlock();
    CHECK(playing.isPlaying());
    CHECK(playing.step() == 5);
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
    const auto target = playing.at(11);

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
        REQUIRE(playing.step() == 5);
    }
    playing.source.prepare(44100, blockFrames);
    playing.playPartOfStep(1.5);
    CHECK(playing.isPlaying());
    CHECK(playing.step() >= 11);
    CHECK(playing.step() <= 12);
}

// The two cases where the playhead shows the same step before and after.
TEST_CASE("going back to the start on the first step is not skipped when the sample rate changes")
{
    Playing playing;
    playing.playPartOfStep(0.8);
    REQUIRE(playing.step() == 0);
    playing.engine.play(playing.at(0));

    playing.source.prepare(44100, blockFrames);
    playing.playPartOfStep(0.8); // The whole first step is heard again.
    CHECK(playing.isPlaying());
    CHECK(playing.step() == 0);
    playing.playPartOfStep(0.4);
    CHECK(playing.step() == 1);
}

TEST_CASE("a jump to the step that plays now is not skipped when the sample rate changes")
{
    Playing playing;
    playing.playSteps(5);
    playing.engine.jumpTo(playing.at(5));

    SUBCASE("while it waits in the queue") {}
    SUBCASE("while it waits for the step to end")
    {
        playing.playOneBlock();
        REQUIRE(playing.step() == 5);
    }
    playing.source.prepare(44100, blockFrames);
    playing.playPartOfStep(1.5); // The step ends, and the jump plays it once more.
    CHECK(playing.isPlaying());
    CHECK(playing.step() == 5);
    playing.playPartOfStep(0.8);
    CHECK(playing.step() == 6);
}

TEST_CASE("Play pressed before there is any sound device starts the song with the first one")
{
    Editor editor;
    LiveEngine engine;
    juce::PropertySet settings;
    ListeningVolume volume{settings};
    EngineSource source{engine, volume};
    engine.setSong(editor.snapshot());
    engine.play(startOfSong(editor.song()));
    source.prepare(48000, blockFrames);

    std::vector<float> left(blockFrames), right(blockFrames);
    source.process(left.data(), right.data(), blockFrames, SoundSource::Clock::now());
    CHECK(engine.playhead().state == PlayState::playing);
}

TEST_CASE("a stopped song stays stopped when the device changes")
{
    Editor editor;
    LiveEngine engine;
    juce::PropertySet settings;
    ListeningVolume volume{settings};
    EngineSource source{engine, volume};
    engine.setSong(editor.snapshot());
    source.prepare(48000, blockFrames);
    source.prepare(44100, blockFrames);

    std::vector<float> left(blockFrames), right(blockFrames);
    source.process(left.data(), right.data(), blockFrames, SoundSource::Clock::now());
    CHECK(engine.playhead().state == PlayState::stopped);
}
