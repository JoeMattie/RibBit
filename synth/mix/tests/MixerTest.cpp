#include "synth/mix/Mixer.h"

#include "core/playback/Timing.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 44100;

/// Eight tracks at volume 80 that all hold the same sound, mixed into memory. The others are turned down.
struct Desk {
    explicit Desk(int frameCount)
        : mixer(sampleRate, frameCount)
        , buffers(frameCount)
        , silence(frameCount)
        , left(frameCount)
        , right(frameCount)
        , frames(frameCount)
    {
        settings.fill({.volume = Volume{0}});
        std::fill_n(settings.begin(), 8, TrackSettings{.volume = Volume{80}});
    }

    /// The mix of a copy of sound(frame) on every track.
    template <typename Sound>
    Levels mix(Sound sound)
    {
        const TrackBlocks tracks = buffers.blocks(frames);
        for (const StereoBlock& track : tracks)
            for (int frame = 0; frame < frames; ++frame)
                track.left[frame] = track.right[frame] = static_cast<float>(sound(frame));
        return mixer.mix(settingsNow(), tracks, silence.blocks(frames), {left, right});
    }

    MixSettings settingsNow() const { return settingsWith(fadersOf(settings, master)); }

    MixSettings settingsWith(const FaderPlaces& faders) const
    {
        return {faders, song.tracks, song.effects, framesPerStep(song.tempo, sampleRate)};
    }

    Song song;
    std::array<TrackSettings, trackCount>& settings = song.tracks;
    Volume& master = song.masterVolume;
    Mixer mixer;
    TrackBuffers buffers;
    TrackBuffers silence;
    std::vector<float> left;
    std::vector<float> right;
    int frames;
};

double toneOf(int frame)
{
    return std::sin(2 * std::numbers::pi * 100 * frame / sampleRate);
}

float steepest(const std::vector<float>& sound)
{
    float most = 0;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

} // namespace

TEST_CASE("a fader can stand between two whole numbers")
{
    const auto levelAt = [](float track, float master) {
        Desk desk(2000);
        const TrackBlocks tracks = desk.buffers.blocks(desk.frames);
        std::ranges::fill(tracks[0].left, 0.5f);
        FaderPlaces places;
        places.tracks[0] = placeOfFader(track);
        places.master = placeOfFader(master);
        return desk.mixer
            .mix(desk.settingsWith(places), tracks, desk.silence.blocks(desk.frames), {desk.left, desk.right})
            .left;
    };
    CHECK(levelAt(2.5f, 100) == doctest::Approx((levelAt(2, 100) + levelAt(3, 100)) / 2));
    CHECK(levelAt(80, 0.5f) == doctest::Approx(levelAt(80, 1) / 2));
}

TEST_CASE("a jump of a fader takes 20 ms, also when a slide goes on from there at once")
{
    constexpr int piece = 64;
    for (const bool isMaster : {false, true}) {
        CAPTURE(isMaster);
        Desk desk(piece);
        const TrackBlocks tracks = desk.buffers.blocks(piece);
        FaderPlaces places = fadersOf(desk.settings, Volume{Volume::highest});
        float& moving = isMaster ? places.master : places.tracks[0];
        moving = 0.9f;
        const auto mix = [&] {
            std::ranges::fill(tracks[0].left, 0.5f); // The mix before has put the fader into it.
            desk.mixer.mix(desk.settingsWith(places), tracks, desk.silence.blocks(piece), {desk.left, desk.right});
            return desk.left.back();
        };
        float open = 0;
        for (int block = 0; block < 10; ++block)
            open = mix() / moving;
        moving = 0.2f;
        for (int frame = 0; frame < static_cast<int>(0.024 * sampleRate); frame += piece) {
            mix();
            moving += 0.001f;
        }
        CHECK(mix() == doctest::Approx(open * moving).epsilon(0.02));
    }
}

TEST_CASE("everything comes out 2 ms late, and unchanged when it is not too loud")
{
    CHECK(Limiter::delayFrames(44100) == 88);
    CHECK(Limiter::delayFrames(48000) == 96);

    Limiter limiter(sampleRate);
    const auto soundAt = [](int frame) { return static_cast<float>(0.89 * toneOf(7 * frame)); };
    for (int start = 0; start < 5000; start += 50) {
        std::vector<float> left(50);
        std::vector<float> right(50);
        for (int frame = 0; frame < 50; ++frame) {
            left[frame] = soundAt(start + frame);
            right[frame] = -left[frame];
        }
        limiter.process({left, right});
        for (int frame = 0; frame < 50; ++frame) {
            const float wanted = start + frame < 88 ? 0.0f : soundAt(start + frame - 88);
            REQUIRE(left[frame] == wanted);
            REQUIRE(right[frame] == -wanted);
        }
    }
}

TEST_CASE("the first sound has its full level at once")
{
    Desk desk(100);
    desk.mix([](int) { return 0.1; });
    CHECK(desk.left[87] == 0.0f);
    CHECK(desk.left[88] == desk.left[99]);
    CHECK(desk.left[88] > 0.1f);
}

TEST_CASE("a track at volume 0 is not heard at all")
{
    Desk desk(100);
    desk.settings.fill({.volume = Volume{0}});
    desk.settings[3].volume = Volume{100};
    const Levels levels = desk.mix([](int) { return 0.5; });
    CHECK(levels.tracks[2] == 0.0f);
    CHECK(levels.tracks[3] == levels.left);
}

TEST_CASE("a moved fader is followed smoothly and exactly")
{
    Desk desk(2000);
    const auto steady = [](int) { return 0.2; };
    desk.mix(steady);
    const float before = desk.left.back();
    desk.settings.fill({.volume = Volume{0}});
    desk.mix(steady);
    CHECK(desk.left[88] < before);
    CHECK(desk.left[88 + 441] == doctest::Approx(before / 2).epsilon(0.01)); // Halfway through 20 ms.
    CHECK(steepest(desk.left) < before / 800);
    CHECK(desk.left.back() == 0.0f);
}

TEST_CASE("mute and solo are faded like a fader, down to exact zeros")
{
    const auto steady = [](int) { return 0.2; };
    for (const bool bySolo : {false, true}) {
        CAPTURE(bySolo);
        Desk desk(2000);
        desk.settings.fill({.volume = Volume{100}});
        desk.settings[7].volume = Volume{0};
        const float before = desk.mix(steady).left;
        const auto untouched = desk.settings;
        if (bySolo)
            desk.settings[7].solo = true;
        else
            desk.settings.fill({.mute = true});
        desk.mix(steady);
        CHECK(desk.left[88 + 441] == doctest::Approx(before / 2).epsilon(0.01)); // Halfway through 20 ms.
        CHECK(steepest(desk.left) < before / 800);
        CHECK(desk.left[88 + 881] == 0.0f);
        CHECK(desk.mix(steady).tracks == Levels{}.tracks);

        desk.settings = untouched;
        desk.mix(steady);
        CHECK(steepest(desk.left) < before / 800);
        CHECK(desk.left.back() == before);
    }
}

TEST_CASE("the master volume turns the whole mix down, but not the level of a track")
{
    Desk full(1000);
    Desk half(1000);
    half.master = Volume{50};
    const auto quiet = [](int frame) { return 0.1 * toneOf(frame); };
    const Levels levels = full.mix(quiet);
    CHECK(half.mix(quiet).tracks == levels.tracks);
    for (int frame = 0; frame < 1000; ++frame)
        REQUIRE(half.left[frame] == full.left[frame] / 2);

    Desk silent(1000);
    silent.master = Volume{0};
    CHECK(silent.mix(quiet).left == 0.0f);
}

TEST_CASE("the metronome's click gets its own volume and the limiter, but no fader's, and shows on no track")
{
    Desk desk(2000);
    desk.settings.fill({.volume = Volume{0}, .mute = true});
    desk.master = Volume{0};
    const auto mixWith = [&desk](float loudness) {
        const std::vector<float> click(2000, loudness);
        const Levels levels = desk.mixer.mix(desk.settingsNow(),
            desk.buffers.blocks(2000),
            desk.silence.blocks(2000),
            {desk.left, desk.right},
            {click, Volume{50}});
        CHECK(std::ranges::all_of(levels.tracks, [](float level) { return level == 0.0f; }));
        CHECK(desk.right == desk.left);
        return desk.left.back();
    };
    CHECK(mixWith(0.4f) == doctest::Approx(0.2));
    CHECK(mixWith(40.0f) == doctest::Approx(Limiter::ceiling));
}

TEST_CASE("a moved master volume is followed smoothly and exactly")
{
    Desk desk(2000);
    const auto steady = [](int) { return 0.2; };
    desk.mix(steady);
    const float before = desk.left.back();
    desk.master = Volume{0};
    desk.mix(steady);
    CHECK(desk.left[88 + 441] == doctest::Approx(before / 2).epsilon(0.01)); // Halfway through 20 ms.
    CHECK(steepest(desk.left) < before / 800);
    CHECK(desk.left.back() == 0.0f);
}

TEST_CASE("a new start in the same song has its volumes at once, but no jump in the echoes that ring on")
{
    Desk desk(2000);
    desk.song.effects[0] = Delay{.left = EchoSteps{4}, .right = EchoSteps{4}, .highCut = HighCut{HighCut::highest}};
    const auto steady = [](int) { return 0.1; };
    const auto nothing = [](int) { return 0.0; };
    const int latest = Limiter::delayFrames(sampleRate);

    SUBCASE("nothing rings")
    {
        desk.mix(steady);
        const float before = desk.left.back();
        desk.master = Volume{50};
        desk.mixer.startAfresh();
        desk.mix(steady);
        CHECK(desk.left[static_cast<std::size_t>(latest)] == doctest::Approx(before / 2));
    }
    SUBCASE("echoes ring")
    {
        desk.settings[0].sends[0] = Volume{100};
        for (int block = 0; block < 12; ++block) // The echo comes after 22050 samples.
            desk.mix(steady);
        desk.mix(nothing);
        const float echo = desk.left.back();
        REQUIRE(echo > 0.01f);
        desk.master = Volume{50};
        SUBCASE("and go on")
        {
            desk.mixer.startAfresh();
            desk.mix(nothing);
            CHECK(steepest(desk.left) < echo / 100);
            CHECK(desk.left.back() == doctest::Approx(echo / 2).epsilon(0.01));
        }
        SUBCASE("and end")
        {
            desk.mixer.endEffects();
            desk.mixer.startAfresh();
            desk.mix(nothing);
            CHECK(steepest(desk.left) < echo / 100);
            CHECK(desk.left.back() == 0.0f);
        }
        SUBCASE("and end, while a first note starts at its level")
        {
            desk.mixer.endEffects();
            desk.mixer.startAfresh();
            desk.mix(steady);
            const int fadeIsOver = latest + 250; // A volume on its way would take 882 samples.
            CHECK(desk.left[static_cast<std::size_t>(fadeIsOver)] == doctest::Approx(desk.left.back()));
        }
    }
}

TEST_CASE("the limiter leaves a loud mix alone that the master volume turns down enough")
{
    Desk desk(2000);
    desk.master = Volume{10};
    const Levels levels = desk.mix([](int) { return 2.0; }); // Eight of them reach 4, and a tenth of that is left.
    CHECK(levels.left == doctest::Approx(0.4));
    CHECK(desk.left[88] == desk.left.back());
}

TEST_CASE("no sample ever goes above -1 dBFS, however loud the tracks")
{
    Desk desk(44100);
    desk.settings.fill({.volume = Volume{100}});
    for (const double loudness : {1.0, 10.0, 1000.0}) {
        const Levels levels = desk.mix([&](int frame) { return loudness * toneOf(frame); });
        CHECK(levels.left <= Limiter::ceiling);
        CHECK(levels.left > 0.85f);
    }
    // Single peaks, which only a limiter that looks ahead can meet without a jump.
    const Levels levels = desk.mix([](int frame) { return frame % 3001 == 0 ? 50.0 : 0.01; });
    CHECK(levels.left <= Limiter::ceiling);
    CHECK(20 * std::log10(Limiter::ceiling) <= -1.0f);
}

TEST_CASE("the limiter turns down before a peak and is back to normal 100 ms after it")
{
    Desk desk(44100);
    const auto quiet = [](int frame) { return 0.1 * toneOf(frame); };
    desk.mix(quiet);
    desk.mix(quiet);
    const std::vector<float> untouched = desk.left;
    desk.mix([&](int frame) { return frame == 22050 ? 100.0 : 0.1 * toneOf(frame); });
    CHECK(desk.left[22049] == untouched[22049]);
    CHECK(std::abs(desk.left[22050 + 80]) < 0.2f * std::abs(untouched[22050 + 80]));
    CHECK(std::abs(desk.left[22050 + 88]) == doctest::Approx(Limiter::ceiling).epsilon(0.001));
    const auto shareAt = [&](int frame) { return desk.left[frame] / untouched[frame]; };
    CHECK(shareAt(22138 + 2315) == doctest::Approx(0.525).epsilon(0.01)); // It goes back in a straight line.
    CHECK(shareAt(22138 + 4300) < 0.99f);
    const auto backToNormal = [](const std::vector<float>& sound) { return std::span(sound).subspan(22138 + 4410); };
    CHECK(std::ranges::equal(backToNormal(desk.left), backToNormal(untouched)));
}

TEST_CASE("the limiter does not bend a steady loud tone")
{
    Desk desk(44100);
    desk.mix([](int frame) { return 2 * toneOf(frame); });
    const float factor = desk.left[22050 + 110] / static_cast<float>(toneOf(22050 + 22));
    for (int frame = 22050; frame < 44100; ++frame)
        REQUIRE(std::abs(desk.left[frame] - factor * static_cast<float>(toneOf(frame - 88))) < 0.05f);
}
