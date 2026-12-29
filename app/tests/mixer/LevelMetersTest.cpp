#include "../controls/Rig.h"
#include "mixer/LevelMeters.h"

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::LevelMeters;

namespace {
const LevelMeters::Clock::time_point start{};
const Levels silence;

// So loud that the meter of track 1 stands at this place.
Levels loudness(float place)
{
    Levels levels;
    constexpr float soft = 0.01f; // Far below the top, where a meter goes no higher.
    levels.tracks[0] = soft;
    levels.tracks[0] = soft * place / metersOf(levels).tracks[0];
    return levels;
}

// Meters that have been looked at once, as by a mixer that is open.
struct OpenMeters {
    OpenMeters() { meters.update(silence, start, 0); }

    float update(const Levels& levels, std::chrono::milliseconds sinceStart, double delay = 0)
    {
        hasMoved = meters.update(levels, start + sinceStart, delay);
        return meters.places().tracks[0];
    }

    LevelMeters meters;
    bool hasMoved = false;
};
} // namespace

TEST_CASE("the meter of four tracks moves as that of a track does, on the scale of the master")
{
    LevelMeters meters;
    meters.update(silence, start, 0);
    Levels levels;
    levels.groups[2] = levels.song = 0.3f;
    REQUIRE(meters.update(levels, start + 10ms, 0));
    const auto full = meters.places();
    CHECK(full.groups[2] > 0.3f);
    CHECK(full.groups[2] == full.master);
    CHECK(full.groups[1] == 0.0f);
    REQUIRE(meters.update(silence, start + 100ms, 0));
    CHECK(meters.places().groups[2] < 0.9f * full.groups[2]);
    CHECK(meters.places().groups[2] == meters.places().master);
    meters.update(silence, start + 3s, 0);
    CHECK(meters.places() == MeterPlaces{});
}

TEST_CASE("a meter rises at once, falls smoothly and ends at the bottom")
{
    OpenMeters open;
    const float full = metersOf(loudness(0.2f)).tracks[0];
    REQUIRE(full > 0.19f);
    CHECK(open.update(loudness(0.2f), 10ms) == full);
    CHECK(open.hasMoved);

    float before = full;
    auto time = 26ms;
    for (; before > 0; time += 16ms) {
        REQUIRE(time < 3s);
        const float now = open.update(silence, time);
        CHECK(open.hasMoved);
        CHECK(now < before);
        if (now > 0)
            CHECK(now > 0.9f * before);
        before = now;
    }
    CHECK(time > 500ms);
    CHECK(open.update(silence, time) == 0.0f);
    CHECK_FALSE(open.hasMoved); // So nothing is drawn while nothing sounds.
}

TEST_CASE("a meter falls just as fast on a slow screen as on a fast one")
{
    const auto placeAfterHalfASecond = [](std::chrono::milliseconds betweenUpdates) {
        OpenMeters open;
        open.update(loudness(1), 0ms);
        for (auto time = betweenUpdates; time < 500ms; time += betweenUpdates)
            open.update(silence, time);
        return open.update(silence, 500ms);
    };
    CHECK(placeAfterHalfASecond(10ms) == doctest::Approx(0.1)); // 20 dB.
    CHECK(placeAfterHalfASecond(33ms) == doctest::Approx(placeAfterHalfASecond(10ms)));
}

TEST_CASE("a quieter sound does not pull a meter down, and a louder one lifts it from wherever it is")
{
    OpenMeters open;
    open.update(loudness(0.5f), 0ms);
    const float falling = open.update(loudness(0.1f), 50ms);
    CHECK(falling < 0.45f);
    CHECK(falling > 0.35f);
    CHECK(open.update(loudness(0.6f), 60ms) == doctest::Approx(0.6));
}

TEST_CASE("a tail that is too soft to hear does not move a meter")
{
    OpenMeters open;
    CHECK(open.update(loudness(0.0009f), 10ms) == 0.0f);
    CHECK_FALSE(open.hasMoved);
    CHECK(open.update(loudness(0.0011f), 20ms) > 0.001f);
    CHECK(open.hasMoved);
}

TEST_CASE("a meter moves when its sound is heard, not when it is worked out")
{
    OpenMeters open;
    constexpr double wireless = 0.2;
    CHECK(open.update(loudness(0.5f), 10ms, wireless) == 0.0f);
    CHECK(open.update(silence, 205ms, wireless) == 0.0f);
    CHECK(open.update(silence, 210ms, wireless) == doctest::Approx(0.5));
}

TEST_CASE("no sound is lost when the screen is late")
{
    OpenMeters open;
    constexpr double wireless = 0.2;
    open.update(loudness(0.5f), 10ms, wireless);
    open.update(loudness(0.8f), 20ms, wireless);
    open.update(loudness(0.1f), 30ms, wireless);
    CHECK(open.update(silence, 600ms, wireless) == doctest::Approx(0.8));
}

TEST_CASE("what was loud before anybody looked does not show")
{
    LevelMeters meters;
    CHECK_FALSE(meters.update(loudness(1), start, 0));
    CHECK_FALSE(meters.update(silence, start + 16ms, 0));
    CHECK(meters.places() == MeterPlaces{});
}

TEST_CASE("the meters follow the engine: a note on its track and on the master, and nothing under MUTE")
{
    test::Rig rig;
    rig.put(2, 0, Note{});
    LevelMeters meters;
    auto time = start;
    const auto run = [&](int frames) {
        rig.run(frames);
        time += std::chrono::milliseconds{1000 * frames / 48000};
        meters.update(rig.app.engine.takeLevels(), time, rig.app.heard.delaySeconds());
        return meters.places();
    };
    run(480);
    rig.app.workspace.togglePlay();
    const auto playing = run(4800);
    CHECK(playing.tracks[2] > 0.1f);
    CHECK(playing.tracks[2] <= static_cast<float>(TrackSettings{}.volume.value()) / 100);
    CHECK(playing.master > 0.01f);
    CHECK(playing.tracks[1] == 0.0f);

    REQUIRE(rig.app.workspace.change(setMuted(2, true)));
    for (int block = 0; block < 25; ++block)
        run(4800);
    CHECK(meters.places() == MeterPlaces{});
}
