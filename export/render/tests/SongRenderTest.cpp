#include "export/render/SongRender.h"

#include "export/render/RenderForExport.h"
#include "export/render/tests/TestSound.h"
#include "synth/engine/SongPlayer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

Song songOfThreeSteps()
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 0}) = Note{};
    song.patterns[0].at({0, 3}) = PatternBreak{};
    return song;
}

Song heldNoteSong(double releaseMs)
{
    Song song = makeNewSong();
    song.instruments[0].controls["sustain"] = 100.0;
    song.instruments[0].controls["release"] = releaseMs;
    song.patterns[0].at({0, 0}) = Note{};
    song.patterns[0].at({0, 4}) = PatternBreak{};
    return song;
}

Song shortNoteInLastBlock()
{
    Song song = makeNewSong();
    song.tempo = Tempo{240};
    song.instruments[0].controls["attack"] = 1.0;
    song.instruments[0].controls["decay"] = 40.0;
    song.instruments[0].controls["sustain"] = 0.0;
    song.instruments[0].controls["release"] = 10.0;
    song.patterns[0].at({0, 3}) = Note{};
    song.patterns[0].at({0, 4}) = PatternBreak{};
    return song;
}

std::vector<float> renderedLeft(const Song& song, double sampleRate)
{
    std::vector<float> left;
    const Status status = renderSong(song, {.sampleRate = sampleRate}, [&](StereoBlock block) -> Status {
        left.insert(left.end(), block.left.begin(), block.left.end());
        return Done{};
    });
    REQUIRE(status.ok());
    return left;
}

std::vector<float> playedLeft(const Song& song, double sampleRate, int frames)
{
    SongPlayer player(sampleRate, {.loopPattern = false, .repeatSong = false});
    player.play(startOfSong(song));
    std::vector<float> left(static_cast<std::size_t>(frames));
    std::vector<float> right(static_cast<std::size_t>(frames));
    player.render(PlayableSong(std::make_shared<const Song>(song)), {left, right});
    left.erase(left.begin(), left.begin() + player.delayFrames());
    return left;
}

void checkEndMatchesPlayback(const Song& song, double sampleRate)
{
    const std::vector<float> rendered = renderedLeft(song, sampleRate);
    const std::vector<float> played = playedLeft(song, sampleRate, static_cast<int>(sampleRate * 12));
    REQUIRE(rendered.size() < played.size());
    CHECK(std::ranges::equal(rendered, std::span(played).first(rendered.size())));
    CHECK(std::ranges::all_of(std::span(played).subspan(rendered.size()), [](float sample) { return sample == 0.0f; }));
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

TEST_CASE("a render has every sample of playback, without the delay of the limiter")
{
    const Song song = songOfThreeSteps();
    std::vector<float> rendered;
    const Status status = renderSong(song, {.sampleRate = 48000}, [&](StereoBlock block) -> Status {
        rendered.insert(rendered.end(), block.left.begin(), block.left.end());
        return Done{};
    });
    REQUIRE(status.ok());

    SongPlayer player(48000, {.loopPattern = false, .repeatSong = false});
    player.play(startOfSong(song));
    std::vector<float> played(96000);
    std::vector<float> right(played.size());
    player.render(PlayableSong(std::make_shared<const Song>(song)), {played, right});
    played.erase(played.begin(), played.begin() + player.delayFrames());

    REQUIRE(rendered.size() < played.size());
    CHECK(rendered[1] != 0.0f); // A wave may begin with one sample of silence.
    CHECK(std::ranges::equal(rendered, std::span(played).first(rendered.size())));
    CHECK(std::ranges::all_of(std::span(played).subspan(rendered.size()), [](float sample) { return sample == 0.0f; }));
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
    song.order = inFirstRow({PatternId{1}, PatternId{1}});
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

TEST_CASE("the length of the longest song is right to the sample")
{
    Song song = makeNewSong();
    song.order.assign(mostOrderEntries, Column::with(PatternId{1}));
    song.shuffle = Shuffle{100}; // Makes no difference to a pattern with an even number of steps.
    song.tempo = Tempo{40};
    // A step at 40 BPM is 0.375 seconds.
    CHECK(songFrames(song, 48000) == std::int64_t{mostOrderEntries} * 32 * 18000);
    song.tempo = Tempo{277};
    const double seconds = mostOrderEntries * 32 * 15 / 277.0;
    CHECK(songFrames(song, 44100) == std::llround(seconds * 44100));
}

TEST_CASE("the tail of a held note is within the range the spec allows")
{
    const Song song = heldNoteSong(2000);
    for (const double sampleRate : {44100.0, 48000.0}) {
        std::int64_t frames = 0;
        const Status status = renderSong(song, {.sampleRate = sampleRate}, [&](StereoBlock block) -> Status {
            frames += block.frames();
            return Done{};
        });
        REQUIRE(status.ok());
        const double tailSeconds = static_cast<double>(frames - songFrames(song, sampleRate)) / sampleRate;
        CHECK(tailSeconds >= 3.23);
        CHECK(tailSeconds <= 3.43);
    }
}

TEST_CASE("a release of 5,950 ms ends before the longest tail, so nothing is faded")
{
    const Song song = heldNoteSong(5950);
    for (const double sampleRate : {44100.0, 48000.0}) {
        Sound played;
        const Status status = renderSong(song, {.sampleRate = sampleRate}, [&](StereoBlock block) -> Status {
            played.add(block);
            return Done{};
        });
        REQUIRE(status.ok());

        const TemporaryFolder folder;
        auto exported = renderForExport(
            song, {.end = SongEnd::soundsFadeOut, .scratchFolder = folder.path, .sampleRate = sampleRate});
        REQUIRE(exported.ok());
        RenderedSong rendered = std::move(exported).value();
        const Sound whole = playAll(rendered);
        CHECK(std::ranges::equal(whole.left, played.left));
        CHECK(std::ranges::equal(whole.right, played.right));
    }
}

TEST_CASE("the end of the held note is the end of playback without the delay")
{
    checkEndMatchesPlayback(heldNoteSong(2000), 48000);
}

TEST_CASE("the end of a short note in the last block is the end of playback without the delay")
{
    checkEndMatchesPlayback(shortNoteInLastBlock(), 48000);
}
