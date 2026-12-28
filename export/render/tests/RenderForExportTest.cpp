#include "export/render/RenderForExport.h"

#include "export/render/HeardSong.h"
#include "export/render/tests/TestSound.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <cmath>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

Sound playback(const Song& song, double tailSeconds, double sampleRate = 48000)
{
    Sound sound;
    const Status status = renderSong(song, {.sampleRate = sampleRate, .longestTailSeconds = tailSeconds}, [&](StereoBlock block) -> Status {
        sound.add(block);
        return Done{};
    });
    REQUIRE(status.ok());
    return sound;
}

Sound exported(const Song& song, SongEnd end, double sampleRate = 48000)
{
    const TemporaryFolder folder;
    auto rendered = renderForExport(song, {.end = end, .scratchFolder = folder.path, .sampleRate = sampleRate});
    REQUIRE(rendered.ok());
    RenderedSong sound = std::move(rendered).value();
    return playAll(sound);
}

std::string refusal(const Song& song, std::optional<PositionRange> positions = {})
{
    const auto known = whyNothingToExport(song, positions); // The same as after the person has chosen a name.
    const TemporaryFolder folder;
    const auto rendered = renderForExport(song, {.scratchFolder = folder.path, .positions = positions});
    REQUIRE(known.has_value() == !rendered.ok());
    if (rendered)
        return "";
    CHECK(folder.fileCount() == 0);
    CHECK(known->message == rendered.error().message);
    return rendered.error().message;
}

} // namespace

TEST_CASE("sounds that fade out by themselves are left as playback has them")
{
    const Sound whole = exported(shortSong(), SongEnd::soundsFadeOut);
    const Sound played = playback(shortSong(), 10);
    REQUIRE(whole.left.size() > 18000);
    CHECK(whole.left == played.left);
    CHECK(whole.right == played.right);
}

TEST_CASE("an exact stop has the length of the song and fades over the last 5 milliseconds")
{
    const Sound whole = exported(shortSong(), SongEnd::stopAtLastStep);
    const Sound played = playback(shortSong(), 0);
    REQUIRE(whole.left.size() == 18000); // Three steps of 6000 samples.
    REQUIRE(played.left.size() == 18000);
    constexpr std::size_t fade = 240;
    for (std::size_t i = 0; i < 18000; ++i) {
        const std::size_t untilEnd = 18000 - 1 - i;
        const float gain = untilEnd >= fade ? 1.0f : static_cast<float>(untilEnd) / static_cast<float>(fade);
        REQUIRE(whole.left[i] == doctest::Approx(played.left[i] * gain).epsilon(1e-5));
    }
    CHECK(whole.left.back() == 0.0f);
    CHECK(whole.right.back() == 0.0f);
}

TEST_CASE("only the chosen positions are exported")
{
    Song song = shortSong();
    Pattern second = song.patterns[0];
    second.id = PatternId{5};
    second.identity = Identity();
    second.at({0, 0}) = Note{.pitch = Pitch{48}};
    song.patterns.push_back(second);
    song.order = inFirstRow({PatternId{1}, PatternId{5}, PatternId{5}});
    Song onlySecond = song;
    onlySecond.order = inFirstRow({PatternId{5}});

    const TemporaryFolder folder;
    const ExportSoundOptions options{.scratchFolder = folder.path, .positions = PositionRange{1, 1}};
    auto rendered = renderForExport(song, options);
    REQUIRE(rendered.ok());
    RenderedSong sound = std::move(rendered).value();
    CHECK(playAll(sound).left == playback(onlySecond, 10, 44100).left);

    for (const PositionRange wrong : {PositionRange{-1, 0}, PositionRange{2, 1}, PositionRange{0, 3}})
        CHECK(refusal(song, wrong) == "There is no such position in the song.");
}

TEST_CASE("a song without a note that plays is refused")
{
    const std::string expected = "There are no notes to export.";
    CHECK(refusal(songWithFourPatterns()) == expected);

    Song song = shortSong();
    CHECK(refusal(song) == "");
    slotIn(song, 0, {7, 0}) = PatternBreak{};
    CHECK(refusal(song) == expected);
    slotIn(song, 0, {7, 0}) = Empty{};
    slotIn(song, 0, {7, 2}) = PatternBreak{};
    song.patterns[0].at({0, 0}) = Empty{};
    CHECK(refusal(song) == expected); // The only note is on the step of the break.

    Song withSpare = shortSong();
    withSpare.order = inFirstRow({PatternId{4}});
    CHECK(refusal(withSpare) == expected); // The patterns with notes do not play.
}

TEST_CASE("cancelling a render leaves no file")
{
    const TemporaryFolder folder;
    for (const double at : {0.01, 0.5, 0.99}) {
        double done = 0;
        const JobControl job{.onProgress = [&](double now) { done = now; }, .shouldCancel = [&] { return done >= at; }};
        const auto rendered = renderForExport(shortSong(), {.scratchFolder = folder.path}, job);
        REQUIRE_FALSE(rendered.ok());
        CHECK(rendered.error().kind == ErrorKind::cancelled);
        CHECK(folder.fileCount() == 0);
    }
}

TEST_CASE("too little space is said in megabytes")
{
    CHECK_FALSE(spaceProblem(1000, 1000));
    const auto problem = spaceProblem(119'000'001, 119'000'000);
    REQUIRE(problem);
    CHECK(problem->message == "Not enough space on this drive. This export needs about 120 MB.");
}
