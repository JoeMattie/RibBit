// A gate in the song that plays: it ends each drum early, another track can open it, and every Play finds its doors
// shut.

#include "synth/engine/SongPlayer.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

using Sound = std::vector<float>;

constexpr double sampleRate = 48000;
constexpr int step = 6000; // At 120 beats per minute.
constexpr int beat = 4 * step;
constexpr int pattern = stepCount * step;

/// Track 1 has a drum on every beat, and goes through this effect. Each one still sounds when the next one comes, 30 dB
/// down.
Song drumsThrough(const Effect& effect)
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls = {{"attack", 1.0}, {"decay", 1000.0}, {"sustain", 0.0}, {"release", 10.0}};
    for (int each = 0; each < stepCount; each += 4)
        slotIn(song, 0, {0, each}) = Note{};
    song.effects.fill(NoEffect{});
    song.effects[1] = effect;
    song.tracks[0].sends[1] = Volume{100};
    return song;
}

class Playing {
public:
    explicit Playing(const Song& song, PlayOptions options = {})
        : player(sampleRate, options), start(startOfSong(song)), playable(std::make_shared<const Song>(song))
    {
    }

    void play() { player.play(start); }
    void change(const Song& song) { playable = PlayableSong(std::make_shared<const Song>(song)); }

    Sound record(int frames)
    {
        Sound left(static_cast<std::size_t>(frames));
        Sound right(left.size());
        const std::size_t before = allocationsOnThisThread();
        player.render(playable, {left, right});
        CHECK(allocationsOnThisThread() == before);
        return left;
    }

    SongPlayer player;

private:
    PlayPosition start;
    PlayableSong playable;
};

Sound soundOf(const Song& song, int frames)
{
    Playing playing(song);
    playing.play();
    return playing.record(frames);
}

std::span<const float> part(const Sound& sound, int from, int to)
{
    return std::span(sound).subspan(static_cast<std::size_t>(from), static_cast<std::size_t>(to - from));
}

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

} // namespace

TEST_CASE("a drum through a gate is whole while it is loud, and over long before the next one")
{
    constexpr int late = 96; // The limiter is 2 ms late.
    const Sound dry = soundOf(drumsThrough(NoEffect{}), pattern + late);
    const Sound sound = soundOf(drumsThrough(Gate{}), pattern + late);
    for (int start = late; start < pattern; start += beat) {
        CAPTURE(start);
        CHECK(std::ranges::equal(part(sound, start + 300, start + 9000), part(dry, start + 300, start + 9000)));
        // It falls by 60 dB in a second. So it is 6 dB under Threshold after 250 ms, and 70 ms later the door is shut.
        CHECK(loudest(part(dry, start + 17000, start + beat)) > 0.001f);
        CHECK(loudest(part(sound, start + 17000, start + beat)) == 0.0f);
    }
}

TEST_CASE("a pad through a gate that listens to a hi-hat has the rhythm of that, also while the hat is muted")
{
    constexpr int late = 96; // The limiter is 2 ms late.
    const auto padThrough = [](const Effect& effect) {
        Song song = songWithFourPatterns();
        song.instruments.resize(2, song.instruments.front());
        song.instruments[0].controls = {{"attack", 1.0}, {"sustain", 100.0}};
        song.instruments[1].controls = {{"attack", 1.0}, {"decay", 100.0}, {"sustain", 0.0}, {"release", 10.0}};
        slotIn(song, 0, {0, 0}) = Note{};
        for (int each = 0; each < stepCount; each += 4)
            slotIn(song, 0, {1, each}) = Note{.instrument = InstrumentNumber{2}};
        song.effects.fill(NoEffect{});
        song.effects[1] = effect;
        song.tracks[0].sends[1] = Volume{100};
        song.tracks[1].mute = true;
        return soundOf(song, pattern + late);
    };
    const Sound dry = padThrough(NoEffect{});
    const Sound chopped = padThrough(Gate{.sidechain = Sidechain{2}});
    const Sound quieter = padThrough(Gate{.range = GateRange{12}, .sidechain = Sidechain{2}});
    CHECK(padThrough(Gate{}) != chopped);
    for (int start = late; start < pattern; start += beat) {
        CAPTURE(start);
        CHECK(std::ranges::equal(part(chopped, start + 300, start + 1500), part(dry, start + 300, start + 1500)));
        CHECK(std::ranges::equal(part(quieter, start + 300, start + 1500), part(dry, start + 300, start + 1500)));
        const auto between = part(dry, start + 9000, start + beat);
        CHECK(loudest(between) > 0.05f);
        CHECK(loudest(part(chopped, start + 9000, start + beat)) == 0);
        CHECK(20 * std::log10(loudest(part(quieter, start + 9000, start + beat)) / loudest(between))
            == doctest::Approx(-12).epsilon(0.001));
    }
}

TEST_CASE("the song keeps every sample while a gate is off or the track with the drums does not go through it")
{
    Song song = drumsThrough(Gate{});
    const Sound dry = soundOf(drumsThrough(NoEffect{}), pattern);
    REQUIRE(soundOf(song, pattern) != dry);
    SUBCASE("off") { song.effects[1] = Gate{.isOn = false}; }
    SUBCASE("switched off by the first step")
    {
        song.patterns[0].automation[{0, 0}].changes = {{"effect.2.gate.on", std::string("off")}};
    }
    SUBCASE("no track") { song.tracks[0].sends[1] = Volume{0}; }
    SUBCASE("only another track")
    {
        song.tracks[0].sends[1] = Volume{0};
        song.tracks[1].sends[1] = Volume{100};
    }
    CHECK(soundOf(song, pattern) == dry);
}

TEST_CASE("a gate that comes to a track in the middle of a loud note does not cut into it")
{
    const Gate slow{.threshold = GateThreshold{-40}, .attack = GateAttack{100}};
    Song before = drumsThrough(NoEffect{});
    before.instruments[0].controls["sustain"] = 100.0;
    Song after = before;
    after.effects[1] = slow;
    SUBCASE("put in") {}
    SUBCASE("switched on") { before.effects[1] = Gate{.isOn = false}; }
    SUBCASE("in place of another effect") { before.effects[1] = Compressor{.isOn = false}; }
    SUBCASE("the amount goes up")
    {
        before = after;
        before.tracks[0].sends[1] = Volume{0};
    }
    Playing playing(before), alone(before);
    for (Playing* each : {&playing, &alone}) {
        each->play();
        each->record(step + 1000);
    }
    playing.change(after);
    const Sound sound = playing.record(2 * step);
    CHECK(loudest(sound) > 0.05f);
    CHECK(sound == alone.record(2 * step));
}

TEST_CASE("a gate that is switched off or taken out in the middle of a song lets the rest of a drum through again")
{
    Song song = drumsThrough(Gate{});
    Playing playing(song), alone(drumsThrough(NoEffect{}));
    for (Playing* each : {&playing, &alone})
        each->play();
    constexpr int isShut = 17000, isGone = 1200; // It lets go within 20 ms, and the limiter is 2 ms late.
    const Sound shut = playing.record(isShut);
    CHECK(loudest(part(shut, isShut - 100, isShut)) == 0.0f);
    alone.record(isShut);

    SUBCASE("switched off") { song.effects[1] = Gate{.isOn = false}; }
    SUBCASE("taken out") { song.effects[1] = NoEffect{}; }
    SUBCASE("the amount goes to 0") { song.tracks[0].sends[1] = Volume{0}; }
    playing.change(song);
    const Sound sound = playing.record(beat), dry = alone.record(beat);
    CHECK(loudest(part(dry, isGone, 6000)) > 0.001f);
    CHECK(std::ranges::equal(part(sound, isGone, beat), part(dry, isGone, beat)));
}

TEST_CASE("a note can let the rest of a drum go past a gate, and another one can send it through again")
{
    constexpr int late = 96, change = 3 * step + late;
    constexpr int setsOut = change - 1056; // 22 ms before. By then, the drum is quiet enough for the door to be shut.
    const Song in = drumsThrough(Gate{});
    Song past = in;
    std::string control;
    ControlValue goesIn, goesPast;
    SUBCASE("by its switch")
    {
        past.effects[1] = Gate{.isOn = false};
        control = "effect.2.gate.on";
        goesIn = std::string("on");
        goesPast = std::string("off");
    }
    SUBCASE("by the amount of the track")
    {
        past.tracks[0].sends[1] = Volume{0};
        control = "track.1.send_2";
        goesIn = 100.0;
        goesPast = 0.0;
    }
    const auto withNote = [&](Song song, const ControlValue& value) {
        song.patterns[0].automation[{0, 3}].changes = {{control, value}};
        return soundOf(song, beat);
    };
    const Sound dry = soundOf(drumsThrough(NoEffect{}), beat), gated = soundOf(in, beat);
    REQUIRE(loudest(part(dry, change, beat)) > 0.001f);
    REQUIRE(loudest(part(gated, setsOut, beat)) == 0);
    const auto isSame = [](const Sound& one, const Sound& other, int from, int to) {
        return std::ranges::equal(part(one, from, to), part(other, from, to));
    };

    const Sound rest = withNote(in, goesPast);
    CHECK(isSame(rest, gated, 0, setsOut));
    CHECK(isSame(rest, dry, change, beat)); // It has let go when the step begins.
    const Sound over = withNote(past, goesIn);
    CHECK(isSame(over, dry, 0, setsOut + 950)); // The door is open at first, for a Hold of 20 ms.
    CHECK(loudest(part(over, setsOut + 960 + 2400 + 10, beat)) == 0);
}

TEST_CASE("another song that opens finds its doors shut, although one of the song before still stands open")
{
    const Gate slow{.attack = GateAttack{20}, .hold = GateHold{1000}, .release = GateRelease{2000}};
    const Song other = drumsThrough(slow);
    Playing playing(drumsThrough(slow)), alone(other);
    playing.play();
    playing.record(step);
    playing.player.stop();
    playing.record(step);
    REQUIRE(playing.player.isSilent());
    CHECK_FALSE(playing.player.isAtRest());

    playing.change(other);
    std::function<void(Playing&)> begin;
    SUBCASE("Play") { begin = [](Playing& each) { each.play(); }; }
    SUBCASE("a key, without Play") { begin = [](Playing& each) { each.player.sound(0, Note{}); }; }
    Sound first;
    for (Playing* each : {&playing, &alone}) {
        each->record(1000);
        begin(*each);
        const Sound sound = each->record(2 * step);
        CHECK(loudest(sound) > 0.05f);
        CHECK((first.empty() || sound == first));
        first = sound;
    }
}

TEST_CASE("each Play out of silence sounds the same, although a door still stands open")
{
    Song song = drumsThrough(
        Gate{.attack = GateAttack{20}, .hold = GateHold{1000}, .release = GateRelease{2000}});
    int playedSteps = 0;
    SUBCASE("after a stop in the middle of a loud note") { playedSteps = 1; }
    SUBCASE("after the end of the song")
    {
        slotIn(song, 0, {3, 8}) = PatternBreak{};
        playedSteps = 8;
    }
    Playing playing(song, {.repeatSong = false});
    playing.play();
    const Sound first = playing.record(playedSteps * step);
    CHECK(loudest(first) > 0.05f);
    playing.player.stop();
    playing.record(step);
    REQUIRE(playing.player.isSilent());
    CHECK_FALSE(playing.player.isAtRest());
    playing.play();
    CHECK(playing.record(playedSteps * step) == first);

    playing.player.stop();
    playing.record(4 * static_cast<int>(sampleRate)); // Hold and Release take 3 seconds.
    CHECK(playing.player.isAtRest());
}
