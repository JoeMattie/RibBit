#include "synth/engine/LiveEngine.h"
#include "synth/engine/tests/GainsInSongRig.h"
#include "synth/mix/EffectChain.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr Stutter quick{.length = StutterLength{1}, .every = StutterEvery{1}, .chop = true};

Sound through(Stutter fill, double rate, int from, int until, Rack rack = Rack::master)
{
    const int frames = static_cast<int>(rate / 8);
    EffectChain chain(rate, frames, 1, rack);
    const MasterPlaces effects{fill};
    chain.makeRoomFor(effects);
    Sound left(static_cast<std::size_t>((until - from) * frames));
    Sound right(left.size());
    for (int n = from; n < until; ++n) {
        auto block = StereoBlock{left, right}.part((n - from) * frames, frames);
        for (int i = 0; i < frames; ++i)
            block.left[i] = block.right[i] = 0.5f + 0.4f * std::sin(static_cast<float>(n * frames + i) * 0.004f);
        const PlaceInPattern here{.step = n, .nextStep = n + 1, .goesOn = true, .stretch = 1,
            .shuffle = Shuffle{0}, .ticks = {std::int64_t{n} * frames * ticksPerStep, ticksPerStep, frames}};
        chain.letThrough(block, chainOf(effects), frames, here);
    }
    return left;
}

} // namespace

TEST_CASE("stutter fills the last step, with a repeatable chance after a mid-song start")
{
    Stutter fill = quick;
    fill.chance = StutterChance{50};
    const auto sound = through(fill, sampleRate, 0, 32);
    const auto later = through(fill, sampleRate, 8, 32);
    CHECK(std::ranges::equal(later, std::span(sound).subspan(8 * step)));
    int hits = 0;
    for (int n = 0; n < 32; ++n) {
        const auto part = std::span(sound).subspan(n * step, step);
        if (std::ranges::count(part, 0.0f) > 100) {
            CHECK(n % 2 == 1);
            ++hits;
        }
    }
    CHECK(hits > 0);
    CHECK(hits < 16);
    fill.chance = StutterChance{0};
    CHECK(std::ranges::count(through(fill, sampleRate, 0, 8), 0.0f) == 0);
}

TEST_CASE("Stutter in the first place of tracks 13-16 repeats on the same steps as in a four-place song")
{
    Stutter fill = quick;
    fill.chance = StutterChance{50};
    const auto sound = through(fill, sampleRate, 0, 32, Rack::group4);
    std::vector<int> hits;
    for (int n = 0; n < 32; ++n)
        if (std::ranges::count(std::span(sound).subspan(n * step, step), 0.0f) > 100)
            hits.push_back(n);
    CHECK(hits == std::vector{1, 3, 13, 15, 17, 21, 25, 27, 29});
}

TEST_CASE("stutter slice edges, reversal and chop stay smooth from 44.1 to 192 kHz")
{
    for (double rate : {44100., 48000., 96000., 192000.}) {
        CAPTURE(rate);
        Stutter fill = quick;
        fill.reverse = true;
        fill.pitch = StutterPitch{12};
        const auto sound = through(fill, rate, 0, 3);
        CHECK(std::ranges::count(sound, 0.0f) > 100);
        float jump = 0;
        for (std::size_t i = 1; i < sound.size(); ++i)
            jump = std::max(jump, std::abs(sound[i] - sound[i - 1]));
        CHECK(jump < 0.025f);
    }
}

TEST_CASE("stutter repeats change with pitch, fade, slow down, reverse and chop")
{
    Stutter fill = quick;
    const auto before = through(fill, sampleRate, 0, 3);
    SUBCASE("pitch") { fill.pitch = StutterPitch{-7}; }
    SUBCASE("fade") { fill.fade = StutterFade{-80}; }
    SUBCASE("swell") { fill.fade = StutterFade{80}; }
    SUBCASE("slow down") { fill.slowDown = StutterSlow{100}; }
    SUBCASE("reverse") { fill.reverse = true; }
    SUBCASE("chop") { fill.chop = false; }
    CHECK(through(fill, sampleRate, 0, 3) != before);
}

TEST_CASE("stutter on Insert, Send, group and Master is independent of block size")
{
    Song song = notesThrough(quick);
    Effect* effect = &song.effects[1];
    SUBCASE("Insert") {}
    SUBCASE("Send") { song.effectsTurnedAround[1] = true; }
    SUBCASE("group") { effect = &song.trackGroups[0].effects[0]; }
    SUBCASE("Master") { effect = &song.masterEffects[0]; }
    song.effects[1] = NoEffect{};
    *effect = quick;
    const auto sound = soundOf(song, 4 * step);
    CHECK(soundOf(song, 4 * step, 73) == sound);
    std::get<Stutter>(*effect).chance = StutterChance{0};
    CHECK(soundOf(song, 4 * step) != sound);
}

TEST_CASE("stutter Hold by hand matches automation on the step and Stop releases it")
{
    Song song = notesThrough(Stutter{.every = StutterEvery{0}, .reverse = true});
    Playing live(song);
    live.play();
    live.record(2 * step);
    live.player.add(SetFreeze{1, true, true});
    const auto held = live.record(3 * step);
    CHECK_FALSE(std::ranges::equal(held, std::span<const float>(soundOf(song, 5 * step)).last(3 * step)));
    live.player.add(SetFreeze{1, false, true});
    const auto released = live.record(step);
    song.patterns[0].automation[{0, 2}].changes = {{"effect.2.stutter.hold", "on"}};
    song.patterns[0].automation[{0, 5}].changes = {{"effect.2.stutter.hold", "off"}};
    Playing automated(song);
    automated.play();
    automated.record(2 * step);
    CHECK(automated.record(3 * step) == held);
    CHECK(automated.record(step) == released);
    live.player.add(SetFreeze{1, true, true});
    live.record(step);
    live.player.stop();
    live.record(8 * step);
    CHECK(live.player.isSilent());
    CHECK(live.record(step) == Sound(step));
}

TEST_CASE("stutter live capture and release allocate nothing on the audio thread")
{
    CHECK(sizeof(SongPlayer) < 24576);
    LiveEngine engine;
    engine.prepare(sampleRate, 480);
    const auto song = std::make_shared<Song>(notesThrough(quick));
    engine.setSong(song);
    engine.play(startOfSong(*song));
    Sound left(480), right(480);
    const auto before = allocationsOnThisThread();
    engine.stutterIn(1, true);
    bool seen = false;
    int silent = 0;
    for (int i = 0; i < 100; ++i) {
        if (i == 26 || i == 62)
            engine.setStutterHold(1, i == 26);
        engine.process(left.data(), right.data(), 480);
        seen |= engine.stutterIn(1, true).has_value();
        if (i >= 30 && i < 60)
            silent += static_cast<int>(std::ranges::count(left, 0.0f));
    }
    CHECK(allocationsOnThisThread() == before);
    CHECK(seen);
    CHECK(silent > 100);
}

TEST_CASE("stutter selects each period and only the final step for a short slice")
{
    Stutter fill = quick;
    for (int index = 0; index <= StutterEvery::highest; ++index) {
        fill.every = StutterEvery{index};
        const int period = stutterPeriods[index];
        const int until = std::max(2, period);
        const auto sound = through(fill, sampleRate, until - 2, until);
        CHECK(std::ranges::count(std::span(sound).first(step), 0.0f) == 0);
        CHECK((std::ranges::count(std::span(sound).last(step), 0.0f) > 0) == (period != 0));
    }
}

TEST_CASE("stutter Hold repeats a full slice at each Length and respects row Mix")
{
    Stutter fill{.every = StutterEvery{0}, .hold = true};
    for (int index = 0; index <= StutterLength::highest; ++index) {
        fill.length = StutterLength{index};
        const auto frames = static_cast<std::size_t>(std::lround(stutterLengths[index] * step));
        const auto sound = through(fill, sampleRate, 0, 9);
        const auto samples = std::span(sound);
        CHECK(std::ranges::equal(samples.subspan(160, frames - 160), samples.subspan(frames + 160, frames - 160)));
    }
    fill.mix = EffectMix{0};
    const auto dry = through(fill, sampleRate, 0, 9);
    fill.hold = false;
    fill.mix = EffectMix{100};
    CHECK(through(fill, sampleRate, 0, 9) == dry);
}

TEST_CASE("stutter keys fade between slices and a full tape stop leaves no DC")
{
    EffectChain chain(sampleRate, step, 1);
    Stutter fill{.length = StutterLength{2}, .every = StutterEvery{0}};
    chain.makeRoomFor(MasterPlaces{fill});
    Sound left(step), right(step);
    float last = 0.5f;
    float largest = 0;
    for (int n = 0; n < 9; ++n) {
        fill.hold = n >= 1 && n < 8;
        fill.reverse = n >= 2;
        fill.chop = n == 3;
        fill.slowDown = StutterSlow{n >= 4 ? 100 : 0};
        std::ranges::fill(left, 0.5f);
        std::ranges::fill(right, -0.5f);
        const PlaceInPattern here{.step = n, .nextStep = n + 1, .goesOn = true, .stretch = 1,
            .shuffle = Shuffle{0}, .ticks = {std::int64_t{n} * step * ticksPerStep, ticksPerStep, step}};
        chain.letThrough({left, right}, chainOf(MasterPlaces{fill}), step, here);
        for (std::size_t i = 0; i < left.size(); ++i) {
            largest = std::max(largest, std::abs(left[i] - last));
            last = left[i];
        }
        if (n == 7)
            CHECK(loudestSample(left) == 0);
    }
    CHECK(largest < 0.01f);
    CHECK(last == 0.5f);
}

TEST_CASE("stutter screen follows the captured right channel, repeat, Reverse, Chop and Slow Down")
{
    StutterEffect effect(48000, 0, 1);
    StutterEffect::Amounts amounts{};
    amounts[0].now = 1;
    Stutter settings{.length = StutterLength{7}, .hold = true, .chop = true};
    SUBCASE("forward") {}
    SUBCASE("reverse") { settings.reverse = true; }
    SUBCASE("slow") { settings.slowDown = StutterSlow{100}; }
    SUBCASE("fade to silence") { settings.fade = StutterFade{-100}; }
    SUBCASE("no send") { amounts[0].now = 0; }
    effect.follow(asHeard(settings), amounts, 1024);
    Sound left(1024), right(1024);
    std::fill_n(right.begin(), 512, 0.5f);
    SUBCASE("silent capture") { std::ranges::fill(right, 0.0f); }
    TrackBlocks tracks{};
    tracks[0] = {left, right};
    const PlaceInPattern here{.step = 0, .nextStep = 1, .goesOn = true, .stretch = 1,
        .shuffle = Shuffle{0}, .ticks = {}};
    const bool silent = right.front() == 0;
    effect.letThrough(tracks, here);
    CHECK_FALSE(effect.picture());
    tracks[0] = StereoBlock{left, right}.part(0, 256);
    effect.letThrough(tracks, here);
    const auto first = effect.picture();
    if (amounts[0].now == 0 || silent) {
        CHECK_FALSE(first);
        return;
    }
    REQUIRE(first);
    CHECK(first->peaks.front() == 0.5f);
    CHECK(first->peaks.back() == 0);
    CHECK(first->chop);
    CHECK(first->reverse == settings.reverse);
    if (settings.slowDown == StutterSlow{100}) {
        CHECK(first->head < 0.25f);
        CHECK(first->head > 0.24f);
    } else {
        CHECK(first->head == (settings.reverse ? 0.75f : 0.25f));
        for (int i = 0; i < 4; ++i)
            effect.letThrough(tracks, here);
        CHECK(effect.picture() == first);
        if (settings.fade == StutterFade{-100}) {
            tracks[0] = {left, right};
            for (int n = 0; n < 4; ++n)
                effect.letThrough(tracks, here);
            CHECK(tracks[0].loudest() == 0);
            CHECK_FALSE(effect.picture());
        }
    }
    effect.end();
    CHECK_FALSE(effect.picture());
}

TEST_CASE("Stutter fills use recent audio immediately after a long Hold")
{
    Stutter fill{.length = StutterLength{10}, .every = StutterEvery{1}, .hold = true};
    EffectChain chain(sampleRate, step, 1);
    chain.makeRoomFor(MasterPlaces{fill});
    for (int n = 0; n < 68; ++n) {
        fill.hold = n < 64;
        const PlaceInPattern here{.step = n, .nextStep = n + 1, .goesOn = true, .stretch = 1,
            .shuffle = Shuffle{0}, .ticks = {std::int64_t{n} * step * ticksPerStep, ticksPerStep, step}};
        Sound left(step, static_cast<float>(n) / 100);
        Sound right = left;
        chain.letThrough({left, right}, chainOf(MasterPlaces{fill}), step, here);
        if (n == 65 || n == 67)
            CHECK(left[step / 2] == doctest::Approx(static_cast<float>(n - 4) / 100));
    }
}
