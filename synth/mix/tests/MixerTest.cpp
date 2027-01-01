#include "synth/mix/Mixer.h"

#include "core/model/Racks.h"
#include "core/playback/Timing.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <initializer_list>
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
        return mixEach([&](std::size_t, int frame) { return sound(frame); });
    }

    /// The same with sound(track, frame).
    template <typename Sound>
    Levels mixEach(Sound sound)
    {
        const TrackBlocks tracks = buffers.blocks(frames);
        for (std::size_t track = 0; track < tracks.size(); ++track)
            for (int frame = 0; frame < frames; ++frame)
                tracks[track].left[frame] = tracks[track].right[frame] = static_cast<float>(sound(track, frame));
        return mixer.mix(settingsNow(), tracks, silence.blocks(frames), {left, right});
    }

    MixSettings settingsNow() const { return settingsWith(fadersOf(song)); }

    MixSettings settingsWith(const FaderPlaces& faders) const
    {
        MixSettings all{faders, rackOf(song), framesPerStep(song.tempo, sampleRate), chainOf(song.masterEffects),
            groupEffectsOf(song)};
        all.fadersAreQuick = fadersAreQuick;
        return all;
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
    bool fadersAreQuick = false; ///< As just before a step that changes one.
};

double toneOf(int frame)
{
    return std::sin(2 * std::numbers::pi * 100 * frame / sampleRate);
}

/// A bass on track 6 that goes through a compressor, which can listen to a kick on another track.
struct BassUnderKick : Desk {
    static constexpr std::size_t bass = 5;

    explicit BassUnderKick(int frameCount = 8000) : Desk(frameCount)
    {
        settings.fill({});
        settings[bass].sends[2] = Volume{100};
    }

    void put(int place, std::size_t kick)
    {
        effectAt(song, place) = Compressor{.threshold = CompressorThreshold{-20},
            .ratio = CompressorRatio{40},
            .attack = CompressorAttack{1},
            .sidechain = CompressorSidechain{static_cast<int>(kick) + 1}};
    }

    /// The kick is as loud as a track can be. `from` is the first frame.
    Levels play(std::size_t kick, int from = 0)
    {
        return mixEach([&](std::size_t track, int frame) {
            const double beat = track == kick ? toneOf(from + frame) : 0;
            return track == bass ? 0.1 * toneOf(2 * (from + frame)) : beat;
        });
    }

    /// At the end, when all has settled.
    float loudness() const { return loudestSample(std::span(left).last(1000)); }
};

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
        FaderPlaces places = fadersOf(desk.song);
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

TEST_CASE("the meter of a sound at full level stands as high as its fader, and an empty one at the bottom")
{
    const auto full = [](int) { return 1.0; };
    for (const int volume : {1, 25, 60, 100}) {
        CAPTURE(volume);
        Desk desk(2000);
        desk.settings.fill({.volume = Volume{0}});
        desk.settings[3] = {.volume = Volume{volume}};
        desk.settings[4] = {.volume = Volume{100}, .mute = true};
        const MeterPlaces places = metersOf(desk.mix(full));
        CHECK(places.tracks[3] == doctest::Approx(volume / 100.0));
        CHECK(places.tracks[2] == 0.0f);
        CHECK(places.tracks[4] == 0.0f);

        desk.settings[4].solo = true; // Now neither of them is heard.
        desk.mix(full);               // The faders are still on their way.
        CHECK(metersOf(desk.mix(full)) == MeterPlaces{});
    }
}

TEST_CASE("the meter of the master stands as high as its fader where the limiter begins, and never above the top")
{
    const auto placeAt = [](int volume, float loudness) {
        Desk desk(2000);
        desk.master = Volume{volume};
        const float open = Desk(2000).mix([](int) { return 1.0; }).song;
        return metersOf(desk.mix([&](int) { return loudness * Limiter::ceiling / open; })).master;
    };
    CHECK(placeAt(100, 1) == doctest::Approx(1));
    CHECK(placeAt(50, 1) == doctest::Approx(0.5));
    CHECK(placeAt(50, 0.5f) == doctest::Approx(0.25));
    CHECK(placeAt(0, 1) == 0.0f);
    CHECK(placeAt(50, 4) == 1.0f);
}

TEST_CASE("the level of the song has its effects and what is louder than the limiter lets through, but no metronome")
{
    Desk desk(2000);
    const Levels loud = desk.mix([](int) { return 2.0; });
    CHECK(loud.song > 2 * Limiter::ceiling);
    CHECK(loud.left <= Limiter::ceiling);

    Desk echoing(2000);
    echoing.song.effects[0] = Delay{.left = EchoSteps{1}, .right = EchoSteps{1}};
    echoing.settings[0].sends[0] = Volume{100};
    echoing.mix([](int) { return 0.5; });
    Levels echo;
    for (int block = 0; block < 4 && echo.song == 0; ++block)
        echo = echoing.mix([](int) { return 0.0; });
    CHECK(echo.song > 0.01f);
    CHECK(echo.tracks == Levels{}.tracks);

    Desk clicking(2000);
    const std::vector<float> click(2000, 0.4f);
    const Levels levels = clicking.mixer.mix(clicking.settingsNow(),
        clicking.buffers.blocks(2000),
        clicking.silence.blocks(2000),
        {clicking.left, clicking.right},
        {click, Volume{100}});
    CHECK(levels.song == 0.0f);
    CHECK(levels.left == doctest::Approx(0.4));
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

TEST_CASE("the volume of four tracks turns down each of them and its level, smoothly and exactly")
{
    Desk desk(2000);
    const auto steady = [](int) { return 0.2; };
    const Levels levelsBefore = desk.mix(steady);
    const float before = desk.left.back();
    desk.song.trackGroups[1].volume = Volume{0};
    desk.mix(steady);
    CHECK(desk.left[88 + 441] == doctest::Approx(0.75 * before).epsilon(0.01)); // Halfway through 20 ms.
    CHECK(steepest(desk.left) < before / 1600);
    CHECK(desk.left.back() == doctest::Approx(before / 2));
    const Levels levels = desk.mix(steady);
    CHECK(levels.tracks[3] == levelsBefore.tracks[3]);
    CHECK(levels.tracks[4] == 0.0f);
    CHECK(desk.mixer.faders()[3] > 0.0f);
    CHECK(desk.mixer.faders()[4] == 0.0f);
}

TEST_CASE("the level of four tracks is that of their sum, after their volume and before the master volume")
{
    Desk desk(400);
    desk.settings.fill({.volume = Volume{100}});
    desk.settings[6].mute = true;
    desk.song.trackGroups[1].volume = Volume{50};
    desk.master = Volume{50};
    const TrackBlocks tracks = desk.buffers.blocks(desk.frames);
    std::array<float, trackCount> steady{};
    steady[0] = 0.1f;
    steady[4] = 0.2f;
    steady[5] = -0.05f;
    steady[6] = 0.5f;
    for (std::size_t track = 0; track < tracks.size(); ++track)
        for (int frame = 0; frame < desk.frames; ++frame)
            tracks[track].left[frame] = tracks[track].right[frame] = steady[track];
    const StereoBlock out{desk.left, desk.right};
    const Levels levels = desk.mixer.mix(desk.settingsNow(), tracks, desk.silence.blocks(desk.frames), out);
    const float full = levels.tracks[0] / 0.1f; // What a fader at 100% multiplies by.
    CHECK(levels.groups[0] == doctest::Approx(levels.tracks[0]));
    CHECK(levels.groups[1] == doctest::Approx(0.15f * full * placeOfFader(50)));
    CHECK(levels.groups[2] == 0.0f);
    CHECK(metersOf(levels).groups[1] == doctest::Approx(metersOf({.song = levels.groups[1]}).master));
}

TEST_CASE("the level of four tracks with effects is that of what comes out of them, and the tracks keep their own")
{
    const auto levelsWith = [](const GroupPlaces& effects) {
        Desk desk(4000);
        desk.song.trackGroups[0].effects = effects;
        desk.song.trackGroups[0].volume = Volume{50};
        desk.mix([](int frame) { return 0.05 * toneOf(frame); });
        return desk.mix([](int frame) { return 0.05 * toneOf(frame + 4000); });
    };
    const Levels plain = levelsWith({}), quieter = levelsWith({TubeDrive{.volume = TubeDriveVolume{-12}}});
    const Levels gone = levelsWith({TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{8000}}});
    REQUIRE(plain.groups[0] > 0.01f);
    CHECK(gone.groups[0] < 0.05f * plain.groups[0]);
    CHECK(quieter.groups[0] < 0.5f * plain.groups[0]);
    CHECK(gone.groups[1] == doctest::Approx(plain.groups[1]));
    CHECK(gone.tracks == plain.tracks);
}

TEST_CASE("just before a step that changes it, a fader takes 5 ms, also that of four tracks")
{
    Desk desk(2000);
    const auto steady = [](int) { return 0.1; };
    desk.mix(steady);
    const float before = desk.left.back();
    SUBCASE("each track")
    {
        for (const std::size_t track : {0, 1, 2, 3})
            desk.settings[track].volume = Volume{0};
    }
    SUBCASE("the volume of four tracks") { desk.song.trackGroups[1].volume = Volume{0}; }
    SUBCASE("MUTE of four tracks") { desk.song.trackGroups[1].mute = true; }
    SUBCASE("Master") { desk.master = Volume{50}; }
    desk.fadersAreQuick = true;
    desk.mix(steady);
    constexpr int late = 88; // By the limiter.
    const auto after = [&](int frames) { return desk.left[static_cast<std::size_t>(late + frames)]; };
    CHECK(after(110) == doctest::Approx(0.75 * before).epsilon(0.01));
    CHECK(after(222) == doctest::Approx(before / 2).epsilon(0.001));
    CHECK(steepest(desk.left) < before / 400);
}

TEST_CASE("a new start in the same song has the volumes of four tracks at once, also while echoes ring")
{
    Desk desk(2000);
    desk.song.effects[0] = Delay{.left = EchoSteps{1}, .right = EchoSteps{1}};
    desk.settings[7].sends[0] = Volume{100};
    const auto steady = [](int) { return 0.1; };
    float before = 0;
    for (int block = 0; block < 6; ++block)
        before = desk.mix(steady).tracks[0];
    desk.song.trackGroups[0].volume = Volume{50};
    desk.mixer.startAfresh();
    CHECK(desk.mix(steady).tracks[0] == doctest::Approx(before / 2));
}

TEST_CASE("a new start does not cut into what rings in a filter when the volume of its four tracks is another one")
{
    constexpr int piece = 50;
    const auto ringing = [](Volume next) {
        Desk desk(piece);
        desk.song.effects[0] = TrackFilter{.cutoff = Cutoff{100}, .resonance = Resonance{100}};
        desk.settings[0].sends[0] = Volume{100};
        for (int start = 0; start < 8000; start += piece)
            desk.mix([&](int frame) { return 0.1 * toneOf(start + frame); });
        const auto nothing = [](int) { return 0.0; };
        for (int start = 0; start < 200; start += piece)
            desk.mix(nothing); // Until the limiter has let the tone through.
        desk.song.trackGroups[0].volume = next;
        desk.mixer.startAfresh();
        std::vector<float> after;
        for (int start = 0; start < 200; start += piece) {
            desk.mix(nothing);
            after.insert(after.end(), desk.left.begin(), desk.left.end());
        }
        return after;
    };
    const auto same = ringing(Volume{100}), quieter = ringing(Volume{0});
    REQUIRE(loudestSample(same) > 0.001f);
    CHECK(same != quieter);
    for (std::size_t frame = 0; frame < same.size(); ++frame) // It goes down in a straight line over 882 samples.
        REQUIRE(std::abs(quieter[frame] - same[frame]) < 0.2f * std::abs(same[frame]) + 1e-6f);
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

TEST_CASE("the effects of Master change all tracks together, before the master volume")
{
    const auto loud = [](int frame) { return 0.4 * toneOf(frame); };
    Desk plain(2000);
    const Levels dry = plain.mix(loud);
    Desk full(2000);
    full.song.masterEffects[2] = Compressor{.threshold = CompressorThreshold{-20}, .attack = CompressorAttack{1}};
    Desk half(2000);
    half.song.masterEffects = full.song.masterEffects;
    half.master = Volume{50};

    const Levels squashed = full.mix(loud);
    CHECK(squashed.song < 0.8f * dry.song);
    CHECK(squashed.tracks == dry.tracks);
    CHECK(half.mix(loud).song == squashed.song / 2);
    for (std::size_t frame = 0; frame < half.left.size(); ++frame)
        REQUIRE(half.left[frame] == full.left[frame] / 2);
}

TEST_CASE("0 dB of a compressor on Master is the top of its meter")
{
    const auto meterAt = [](double decibels) {
        Desk desk(8000);
        const float open = Desk(8000).mix([](int) { return 1.0; }).song;
        desk.song.masterEffects[0] = Compressor{.threshold = CompressorThreshold{-12},
            .ratio = CompressorRatio{CompressorRatio::highest},
            .attack = CompressorAttack{1},
            .gain = CompressorGain{0}};
        const double loudness = std::pow(10.0, decibels / 20) * Limiter::ceiling / open;
        desk.mix([&](int) { return loudness; });
        return 20 * std::log10(metersOf(desk.mix([&](int) { return loudness; })).master);
    };
    CHECK(meterAt(-13) == doctest::Approx(-13).epsilon(0.001));
    CHECK(meterAt(-2) == doctest::Approx(-11.5).epsilon(0.05)); // 20:1 leaves half a decibel of ten.
}

TEST_CASE("in every rack, a compressor listens to a muted track, which makes room without being heard")
{
    BassUnderKick plain;
    plain.play(trackCount);
    for (const Rack rack : {Rack::tracks, Rack::group2, Rack::master})
        for (std::size_t kick = 0; kick < trackCount; ++kick) {
            if (kick == BassUnderKick::bass)
                continue;
            CAPTURE(firstPlaceOf(rack));
            CAPTURE(kick);
            BassUnderKick duck;
            duck.put(firstPlaceOf(rack) + 2, kick);
            duck.settings[kick].mute = true;
            const Levels levels = duck.play(kick);
            CHECK(levels.tracks[kick] == 0);
            // The top of the meter of a track is 20 dB over the threshold, and one of these is left.
            CHECK(20 * std::log10(duck.loudness() / plain.loudness()) == doctest::Approx(-19).epsilon(0.005));

            BassUnderKick silent;
            silent.put(firstPlaceOf(rack) + 2, kick);
            silent.settings[kick].mute = true;
            silent.play(trackCount);
            CHECK(silent.left == plain.left);
        }
}

TEST_CASE("a compressor listens to a track before its fader, MUTE, SOLO and effects")
{
    constexpr std::size_t kick = 0;
    const auto levelOfBass = [](BassUnderKick& duck) {
        duck.play(kick);
        return duck.play(kick).tracks[BassUnderKick::bass]; // When it has settled.
    };
    BassUnderKick plain;
    BassUnderKick muted;
    muted.put(2, kick);
    muted.settings[kick].mute = true;
    const float squashed = levelOfBass(muted);
    REQUIRE(squashed < 0.2f * levelOfBass(plain));

    BassUnderKick duck;
    duck.put(2, kick);
    TrackSettings& track = duck.settings[kick];
    SUBCASE("heard") {}
    SUBCASE("a low fader") { track.volume = Volume{10}; }
    SUBCASE("a fader at 0") { track.volume = Volume{0}; }
    SUBCASE("the bass on SOLO") { duck.settings[BassUnderKick::bass].solo = true; }
    SUBCASE("its four tracks muted") { duck.song.trackGroups[0].mute = true; }
    SUBCASE("its four tracks at 0") { duck.song.trackGroups[0].volume = Volume{0}; }
    SUBCASE("an effect that leaves next to nothing")
    {
        duck.song.effects[0] = TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{18000}};
        track.sends[0] = Volume{100};
    }
    CHECK(levelOfBass(duck) == squashed);
}

TEST_CASE("a track that goes through and is its own Sidechain sounds as without one, sample by sample")
{
    const auto play = [](CompressorSidechain sidechain) {
        BassUnderKick duck;
        duck.song.effects[2] = Compressor{.threshold = CompressorThreshold{-36}, .sidechain = sidechain};
        duck.settings[BassUnderKick::bass].volume = Volume{100};
        duck.play(trackCount);
        return duck.left;
    };
    CHECK(play(CompressorSidechain{BassUnderKick::bass + 1}) == play(CompressorSidechain{0}));
    CHECK(play(CompressorSidechain{1}) != play(CompressorSidechain{0}));
}

TEST_CASE("in every rack, a muted hi-hat opens a gate for a pad, before its fader, SOLO and effects")
{
    constexpr std::size_t hat = 0;
    constexpr std::size_t pad = 5;
    const auto levelOfPad = [](Desk& desk, bool isPlayed) {
        const auto play = [&] {
            return desk.mixEach([&](std::size_t track, int frame) {
                return track == pad ? 0.1 * toneOf(frame) : track == hat && isPlayed ? toneOf(2 * frame) : 0.0;
            });
        };
        play();
        play(); // By now it has settled.
        return loudestSample(desk.left);
    };
    const auto putGate = [](Desk& desk, Rack rack) {
        desk.settings.fill({});
        desk.settings[pad].sends[2] = Volume{100};
        desk.settings[hat].mute = true;
        // Without a Sidechain, the pad does not get over this one.
        effectAt(desk.song, firstPlaceOf(rack) + 2) =
            Gate{.threshold = GateThreshold{-3}, .sidechain = Sidechain{static_cast<int>(hat) + 1}};
    };
    Desk plain(8000);
    putGate(plain, Rack::tracks);
    plain.song.effects = {};
    const float open = levelOfPad(plain, true);
    REQUIRE(open > 0.01f);

    for (const Rack rack : {Rack::tracks, Rack::group2, Rack::master}) {
        CAPTURE(firstPlaceOf(rack));
        const auto check = [&](const std::function<void(Song&)>& change) {
            Desk desk(8000);
            putGate(desk, rack);
            change(desk.song);
            CHECK(levelOfPad(desk, true) == open);
            Desk silent(8000);
            putGate(silent, rack);
            change(silent.song);
            CHECK(levelOfPad(silent, false) == 0);
        };
        check([](Song&) {});
        check([](Song& song) { song.tracks[hat].volume = Volume{0}; });
        check([](Song& song) { song.tracks[pad].solo = true; });
        check([](Song& song) { song.trackGroups[0].mute = true; });
        check([](Song& song) {
            song.effects[0] = TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{18000}};
            song.tracks[hat].sends[0] = Volume{100};
        });
        Desk alone(8000);
        putGate(alone, rack);
        std::get<Gate>(effectAt(alone.song, firstPlaceOf(rack) + 2)).sidechain = Sidechain{0};
        CHECK(levelOfPad(alone, true) == 0);
    }
}

TEST_CASE("behind a Maximizer, a bass makes room when the kick comes, and not before")
{
    // The bass, without the time that all of it comes late. It is in blocks that are shorter than that.
    const auto play = [](Rack rack, std::initializer_list<int> maximizers) {
        constexpr int framesOfBlock = 50;
        constexpr std::size_t kick = 0;
        BassUnderKick duck(framesOfBlock);
        duck.put(firstPlaceOf(rack) + 2, kick);
        duck.settings[kick].mute = true;
        for (const int place : maximizers)
            effectAt(duck.song, place) = Maximizer{.loudness = MaximizerLoudness{0}};
        std::vector<float> all;
        for (int block = 0; block < 60; ++block) {
            // The kick comes in the middle.
            duck.play(block < 30 ? trackCount : kick, block * framesOfBlock);
            all.insert(all.end(), duck.left.begin(), duck.left.end());
        }
        const MixSettings settings = duck.settingsNow();
        const auto late = all.begin()
            + duck.mixer.delayFrames(settings.rack, settings.groupEffects, settings.masterEffects);
        return std::vector(late, late + 2000);
    };
    const std::vector<float> alone = play(Rack::group2, {});
    REQUIRE(loudestSample(std::span(alone).last(200)) < 0.2f * loudestSample(std::span(alone).first(1400)));
    const int ofBass = firstPlaceOf(Rack::group2);
    const int ofOthers = firstPlaceOf(Rack::group4);
    const int ofMaster = firstPlaceOf(Rack::master);
    CHECK(play(Rack::group2, {ofBass}) == alone);
    CHECK(play(Rack::group2, {ofOthers, ofMaster}) == alone);
    CHECK(play(Rack::master, {ofBass}) == play(Rack::master, {}));
    CHECK(play(Rack::master, {ofOthers, ofOthers + 1, ofMaster}) == play(Rack::master, {}));
}

TEST_CASE("the metronome's click goes past the effects of Master")
{
    Desk desk(2000);
    desk.song.masterEffects[0] = TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{18000}};
    const std::vector<float> click(2000, 0.4f);
    desk.mixer.mix(desk.settingsNow(),
        desk.buffers.blocks(2000),
        desk.silence.blocks(2000),
        {desk.left, desk.right},
        {click, Volume{100}});
    CHECK(desk.left.back() == 0.4f);
}

TEST_CASE("through-zero flangers on Send keep the click in time with a dry track")
{
    constexpr int frames = 4000;
    Desk desk(frames);
    desk.song.effects.fill(Flanger{.throughZero = true});
    desk.song.effectsTurnedAround.fill(true);
    for (int i = 0; i + 1 < effectPlaceCount; ++i)
        desk.song.effectGoals[static_cast<std::size_t>(i)] = ToEffect{i + 1};
    SUBCASE("with the longest wait in the groups and on Master")
    {
        desk.song.trackGroups[0].effects.fill(Maximizer{.loudness = MaximizerLoudness{0}});
        desk.song.masterEffects.fill(Maximizer{.loudness = MaximizerLoudness{0}});
    }
    SUBCASE("without other effects") {}
    const auto tracks = desk.buffers.blocks(frames);
    tracks[0].left[0] = 0.25f;
    std::vector<float> click(frames);
    click[0] = 0.25f;
    desk.mixer.mix(desk.settingsNow(), tracks, desk.silence.blocks(frames), {desk.left, desk.right},
        {click, Volume{100}});
    const auto first = [](const auto& samples) {
        return std::ranges::find_if(samples, [](float sample) { return sample != 0; }) - samples.begin();
    };
    const auto track = std::ranges::mismatch(desk.left, desk.right).in1 - desk.left.begin();
    REQUIRE(track < frames);
    CHECK(first(desk.right) == track);
}

TEST_CASE("behind a maximizer, the metronome's click is as late as the song")
{
    constexpr int frames = 4000;
    const auto mixWith = [](int maximizers) {
        Desk desk(frames);
        std::fill_n(desk.song.masterEffects.begin(), maximizers, Maximizer{.loudness = MaximizerLoudness{0}});
        std::vector<float> click(1000, 0);
        click.resize(frames, 0.25f);
        desk.mixer.mix(desk.settingsNow(),
            desk.buffers.blocks(frames),
            desk.silence.blocks(frames),
            {desk.left, desk.right},
            {click, Volume{100}});
        CHECK(desk.mixer.delayFrames({}, {}, chainOf(desk.song.masterEffects)) == 88 + maximizers * 132); // 2 and 3 ms.
        const auto first = std::ranges::find_if(desk.left, [](float sample) { return sample != 0; });
        REQUIRE(first != desk.left.end());
        CHECK(*first == 0.25f);
        const auto framesBefore = first - desk.left.begin();
        CHECK_FALSE(desk.mixer.isAtRest()); // The last of the click is still to come.
        desk.mix([](int) { return 0; });
        CHECK(desk.mixer.isAtRest());
        return framesBefore;
    };
    for (const int maximizers : {0, 1, 4})
        CHECK(mixWith(maximizers) == 1000 + 88 + maximizers * 132);
}

TEST_CASE("echoes of the tracks that are ended go through the effects of Master to their last sample")
{
    Desk desk(2000);
    desk.song.effects[0] = Delay{.left = EchoSteps{1}, .right = EchoSteps{1}, .highCut = HighCut{HighCut::highest}};
    desk.settings[0].sends[0] = Volume{100};
    desk.song.masterEffects[1] = TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{2000}};
    for (int block = 0; block < 12; ++block)
        desk.mix([](int) { return 0.5; });
    REQUIRE(std::abs(desk.left.back()) < 0.001f); // The filter leaves nothing of a steady sound.
    SUBCASE("in the same song") { desk.mixer.endEffects(); }
    SUBCASE("because another song is opened") { desk.mixer.leaveSong(); }
    CHECK_FALSE(desk.mixer.isSilent());
    desk.mix([](int) { return 0.5; });
    const std::span<const float> end = std::span(desk.left).subspan(100);
    float loudest = 0;
    for (const float sample : end)
        loudest = std::max(loudest, std::abs(sample));
    CHECK(loudest < 0.01f);
}
