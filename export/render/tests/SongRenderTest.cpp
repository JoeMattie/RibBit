#include "export/render/SongRender.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {

Song songOfThreeSteps()
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 0}) = Note{};
    song.patterns[0].at({0, 3}) = PatternBreak{};
    return song;
}

} // namespace

TEST_CASE("without a tail, the render is exactly as long as the song")
{
    int frames = 0;
    const Status status = renderSong(songOfThreeSteps(), {.sampleRate = 48000, .longestTailSeconds = 0}, [&](StereoBlock block) -> Status {
        frames += block.frames();
        return Done{};
    });
    REQUIRE(status.ok());
    CHECK(frames == 18000); // Three steps of 6000 samples.
}

TEST_CASE("the last sound fades out instead of being cut off")
{
    int frames = 0;
    float last = 1;
    const Status status = renderSong(songOfThreeSteps(), {.sampleRate = 48000}, [&](StereoBlock block) -> Status {
        frames += block.frames();
        last = block.left.back();
        return Done{};
    });
    REQUIRE(status.ok());
    CHECK(frames > 18000);
    CHECK(frames < 18000 + 48000);
    CHECK(last == 0.0f);
}

TEST_CASE("a render can be cancelled")
{
    const Status status = renderSong(
        songOfThreeSteps(), {}, [](StereoBlock) -> Status { return Done{}; },
        {.onProgress = {}, .shouldCancel = [] { return true; }});
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::cancelled);
}

TEST_CASE("a song that ends in silence gets no tail")
{
    int frames = 0;
    const Status status = renderSong(makeNewSong(), {.sampleRate = 48000}, [&](StereoBlock block) -> Status {
        frames += block.frames();
        return Done{};
    });
    REQUIRE(status.ok());
    CHECK(frames == 192000); // 32 steps of 6000 samples.
}

TEST_CASE("the length of a song is known before it is rendered")
{
    Song song = songOfThreeSteps();
    song.order = {PatternId{1}, PatternId{1}};
    CHECK(songFrames(song, 48000) == 36000);
    CHECK(songFrames(song, 48000, PositionRange{1, 1}) == 18000);
    CHECK(songFrames(song, 48000, PositionRange{1, 2}) == 0);
}

TEST_CASE("a song that cannot play is refused")
{
    Song song = songOfThreeSteps();
    song.patterns[0].at({0, 0}) = PatternBreak{};
    const Status status = renderSong(song, {}, [](StereoBlock) -> Status { return Done{}; });
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::refused);
}
