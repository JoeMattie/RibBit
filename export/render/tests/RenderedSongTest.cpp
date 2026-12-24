#include "export/render/RenderedSong.h"

#include "export/render/tests/TestSound.h"

#include <doctest/doctest.h>

#include <cmath>
#include <limits>

using namespace iconsequence;
using namespace iconsequence::test;

TEST_CASE("sound comes back exactly as it went in, as often as asked")
{
    Sound sound;
    for (int i = 0; i < 10000; ++i) { // More than two blocks.
        sound.left.push_back(std::sin(static_cast<float>(i)) * 0.7f);
        sound.right.push_back(static_cast<float>(i) / 20000.0f);
    }
    const TemporaryFolder folder;
    RenderedSong song = store(folder, sound);
    CHECK(song.frames() == 10000);
    CHECK(song.decibelsTurnedDown() == 0);
    for (int time = 0; time < 2; ++time) {
        const Sound played = playAll(song);
        CHECK(played.left == sound.left);
        CHECK(played.right == sound.right);
    }
}

TEST_CASE("the scratch file goes away with the sound")
{
    const TemporaryFolder folder;
    {
        const RenderedSong song = store(folder, {{0.1f}, {0.2f}});
        CHECK(folder.fileCount() == 1);
        const std::string name = std::filesystem::directory_iterator(folder.path)->path().filename().string();
        CHECK(name.starts_with(RenderedSong::scratchFilePrefix));
    }
    CHECK(folder.fileCount() == 0);
}

TEST_CASE("a sample above full scale turns the whole song down to -1 dBFS")
{
    const TemporaryFolder folder;
    // 1.1749 is 1.4 dB above full scale.
    RenderedSong song = store(folder, {{0.5f, 0.25f}, {-1.1749f, 0}});
    CHECK(song.decibelsTurnedDown() == doctest::Approx(2.4).epsilon(0.001));
    const Sound played = playAll(song);
    const double loudest = std::pow(10, -1 / 20.0);
    CHECK(played.right[0] == doctest::Approx(-loudest).epsilon(1e-6));
    CHECK(played.left[0] == doctest::Approx(loudest * 0.5 / 1.1749).epsilon(1e-6));
    CHECK(played.left[1] == doctest::Approx(loudest * 0.25 / 1.1749).epsilon(1e-6));
}

TEST_CASE("a sample at exactly full scale is left alone")
{
    const TemporaryFolder folder;
    RenderedSong song = store(folder, {{1.0f}, {-1.0f}});
    CHECK(song.decibelsTurnedDown() == 0);
    CHECK(playAll(song).left[0] == 1.0f);
}

TEST_CASE("something that is not a number stops the export")
{
    const TemporaryFolder folder;
    for (const float broken : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
        RenderedSong song = store(folder, {});
        std::vector<float> left{0, 0, 0};
        std::vector<float> right{0, 0, broken};
        const Status added = song.add({left, right});
        REQUIRE_FALSE(added.ok());
        CHECK(added.error().message == "Something went wrong while making the sound.");
    }
}

TEST_CASE("a folder that is not there gives an error")
{
    const TemporaryFolder folder;
    const auto song = RenderedSong::create(folder.path / "missing", 44100);
    REQUIRE_FALSE(song.ok());
    CHECK(song.error().kind == ErrorKind::cannotWrite);
}

TEST_CASE("playing stored sound can be cancelled, and passes on an error")
{
    const TemporaryFolder folder;
    RenderedSong song = store(folder, {std::vector<float>(20000), std::vector<float>(20000)});
    int blocks = 0;
    const auto count = [&](StereoBlock) -> Status {
        ++blocks;
        return Done{};
    };
    const Status cancelled = song.play(count, {.onProgress = {}, .shouldCancel = [&] { return blocks == 2; }});
    REQUIRE_FALSE(cancelled.ok());
    CHECK(cancelled.error().kind == ErrorKind::cancelled);
    CHECK(blocks == 2);

    const Status failed = song.play([](StereoBlock) -> Status { return Error{ErrorKind::cannotWrite, "Full."}; });
    REQUIRE_FALSE(failed.ok());
    CHECK(failed.error().message == "Full.");
}
