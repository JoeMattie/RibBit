// Distortion in a playing song: FX rack, 4-track group strip, Master, automation slides, and block-size invariance.

#include "synth/engine/tests/GainsInSongRig.h"

#include <algorithm>
#include <cmath>
#include <span>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr Distortion crunch{
    .gain = DistortionGain{75}, .scoop = DistortionScoop{40}, .sweetSpot = DistortionSweetSpot{700}};

Song onGroup(Song song, const Effect& effect)
{
    song.effects.fill(NoEffect{});
    song.trackGroups[0].effects[0] = effect;
    return song;
}

Song onMaster(Song song, const Effect& effect)
{
    song.effects.fill(NoEffect{});
    song.masterEffects[1] = effect;
    return song;
}

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float s : sound)
        most = std::max(most, std::abs(s));
    return most;
}

} // namespace

TEST_CASE("a song keeps every sample while distortion is off or no track goes through it")
{
    Song song = notesThrough(crunch);
    Song dry = song;
    dry.effects.fill(NoEffect{});
    const Sound expected = soundOf(dry, 4 * step);
    REQUIRE(soundOf(song, 4 * step) != expected);
    REQUIRE(soundOf(onGroup(song, crunch), 4 * step) != expected);
    REQUIRE(soundOf(onMaster(song, crunch), 4 * step) != expected);

    constexpr Distortion off{.isOn = false};
    SUBCASE("off in rack") { song.effects[1] = off; }
    SUBCASE("off on group") { song = onGroup(song, off); }
    SUBCASE("off on Master") { song = onMaster(song, off); }
    SUBCASE("no track send") { song.tracks[0].sends[1] = Volume{0}; }
    SUBCASE("only another track")
    {
        song.tracks[0].sends[1] = Volume{0};
        song.tracks[1].sends[1] = Volume{100};
    }
    CHECK(soundOf(song, 4 * step) == expected);
}

TEST_CASE("each Play out of silence sounds identical through distortion, across rack, group and Master")
{
    Song song = notesThrough(crunch);
    SUBCASE("in the rack") {}
    SUBCASE("on a group") { song = onGroup(song, crunch); }
    SUBCASE("on Master") { song = onMaster(song, crunch); }
    Playing playing(song);
    playing.play();
    const Sound first = playing.record(2 * step);
    playing.record(1234);
    playing.player.stop();
    playing.record(4 * step);
    REQUIRE(playing.player.isSilent());
    CHECK(playing.player.isAtRest());
    playing.play();
    CHECK(playing.record(2 * step) == first);
}

TEST_CASE("rests stay silent through distortion at full gain")
{
    Song song = notesThrough(Distortion{.gain = DistortionGain{100}, .scoop = DistortionScoop{-100}});
    song.instruments[0].controls = {{"attack", 1.0}, {"decay", 50.0}, {"sustain", 0.0}, {"release", 10.0}};
    for (int each = 1; each < stepCount; ++each)
        slotIn(song, 0, {0, each}) = Empty{};
    SUBCASE("in the rack") {}
    SUBCASE("on a group") { song = onGroup(song, std::get<Distortion>(song.effects[1])); }
    SUBCASE("on Master") { song = onMaster(song, std::get<Distortion>(song.effects[1])); }

    const Sound sound = soundOf(song, 8 * step);
    CHECK(loudest(std::span(sound).first(step)) > 0.05f);
    CHECK(loudest(std::span(sound).last(2 * step)) == 0.0f);
}

TEST_CASE("a song with distortions sounds identical in blocks of any size while notes slide all settings")
{
    Song song = notesThrough(Distortion{});
    song.trackGroups[0].effects[0] = Distortion{.gain = DistortionGain{40}, .scoop = DistortionScoop{50}};
    song.masterEffects[2] = Distortion{.gain = DistortionGain{30}, .sweetSpot = DistortionSweetSpot{1500}};
    Automation& automation = song.patterns[0].automation;
    automation[{0, 1}].changes = {{"track.1.send_2", 40.0}, {"effect.2.distortion.gain", 20.0},
        {"group.1.effect.1.distortion.scoop", -50.0}, {"master.effect.3.distortion.sweet_spot", 300.0}};
    automation[{0, 9}] = {.changes = {{"track.1.send_2", 100.0}, {"effect.2.distortion.gain", 95.0},
                              {"effect.2.distortion.bass", 80.0}, {"effect.2.distortion.treble", 30.0},
                              {"effect.2.distortion.scoop", 75.0}, {"effect.2.distortion.sweet_spot", 2400.0},
                              {"effect.2.distortion.volume", -4.5}, {"group.1.effect.1.distortion.scoop", 80.0},
                              {"master.effect.3.distortion.gain", 85.0}, {"master.effect.3.distortion.sweet_spot", 2800.0}},
        .glide = true};
    automation[{0, 13}].changes = {{"effect.2.distortion.on", std::string("off")}};

    const Sound whole = soundOf(song, 16 * step, 512);
    CHECK(soundOf(song, 16 * step, 73) == whole);
    CHECK(soundOf(song, 16 * step, 17) == whole);
}
