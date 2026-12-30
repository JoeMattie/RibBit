// Chorus in a playing song: FX Insert/Send, 4-track group strip, Master, Sync mid-song jump,
// strip Mix two-way link (no double blend), automation glides, and block-size invariance.

#include "synth/engine/tests/GainsInSongRig.h"

#include <algorithm>
#include <cmath>
#include <span>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr Chorus lush{.speed = ChorusSpeed{80},
    .depth = ChorusDepth{60},
    .voices = ChorusVoices{4},
    .stereo = ChorusStereo{85},
    .mix = ChorusMix{55}};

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
    float most = 0.0f;
    for (const float s : sound)
        most = std::max(most, std::abs(s));
    return most;
}

} // namespace

TEST_CASE("a song keeps every sample while chorus is off or no track goes through it")
{
    Song song = notesThrough(lush);
    Song dry = song;
    dry.effects.fill(NoEffect{});
    const Sound expected = soundOf(dry, 4 * step);
    REQUIRE(soundOf(song, 4 * step) != expected);
    REQUIRE(soundOf(onGroup(song, lush), 4 * step) != expected);
    REQUIRE(soundOf(onMaster(song, lush), 4 * step) != expected);

    constexpr Chorus off{.isOn = false};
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

TEST_CASE("chorus works on FX Insert, FX Send, 4-track strip, and Master, and rests cleanly after Stop")
{
    Song song = notesThrough(lush);
    SUBCASE("FX Insert") {}
    SUBCASE("FX Send") { song.effectsTurnedAround[1] = true; }
    SUBCASE("4-track strip") { song = onGroup(song, lush); }
    SUBCASE("Master") { song = onMaster(song, lush); }

    Playing playing(song);
    playing.play();
    const Sound first = playing.record(4 * step);
    playing.record(1234);
    playing.player.stop();
    playing.record(12 * step);
    REQUIRE(playing.player.isSilent());
    CHECK(playing.player.isAtRest());
    playing.play();
    CHECK(playing.record(4 * step) == first);
}

TEST_CASE("rests stay silent through chorus even with Warm and Clean bass on")
{
    Song song = notesThrough(Chorus{.depth = ChorusDepth{100},
        .voices = ChorusVoices{8},
        .stereo = ChorusStereo{100},
        .cleanBass = ChorusBass{150},
        .warm = true,
        .mix = ChorusMix{100}});
    song.instruments[0].controls = {{"attack", 1.0}, {"decay", 50.0}, {"sustain", 0.0}, {"release", 10.0}};
    for (int each = 1; each < stepCount; ++each)
        slotIn(song, 0, {0, each}) = Empty{};
    SUBCASE("in the rack") {}
    SUBCASE("on a group") { song = onGroup(song, std::get<Chorus>(song.effects[1])); }
    SUBCASE("on Master") { song = onMaster(song, std::get<Chorus>(song.effects[1])); }

    const Sound sound = soundOf(song, 10 * step);
    CHECK(loudest(std::span(sound).first(step)) > 0.05f);
    CHECK(loudest(std::span(sound).last(2 * step)) == 0.0f);
}

TEST_CASE("synced chorus stays phase-locked across mid-song jump")
{
    constexpr Chorus synced{.sync = true,
        .steps = ChorusSteps{8},
        .depth = ChorusDepth{90},
        .voices = ChorusVoices{1},
        .stereo = ChorusStereo{0},
        .mix = ChorusMix{100}};
    Song song = notesThrough(synced);
    song.instruments[0].controls = {{"attack", 1.0}, {"decay", 100.0}, {"sustain", 100.0}, {"release", 10.0}};
    for (int each = 0; each < stepCount; ++each)
        slotIn(song, 0, {0, each}) = Empty{};
    // Place an identical fresh note at step 0 and at step 12 (1.5 cycles into an 8-step sync wave).
    slotIn(song, 0, {0, 0}) = Note{.pitch = Pitch{60}, .velocity = Velocity{100}};
    slotIn(song, 0, {0, 4}) = Stop{};
    slotIn(song, 0, {0, 12}) = Note{.pitch = Pitch{60}, .velocity = Velocity{100}};
    slotIn(song, 0, {0, 16}) = Stop{};

    // Render straight through from step 0 and slice steps 12..16.
    Playing straight(song);
    straight.play();
    straight.record(12 * step);
    const Sound fromStraight = straight.record(4 * step);

    // Jump straight to step 12 from silence and render steps 12..16.
    Playing jumped(song);
    jumped.player.play(PlayPosition{.place = 0, .step = 12});
    const Sound fromJump = jumped.record(4 * step);

    CHECK(fromJump == fromStraight);
}

TEST_CASE("a song with choruses sounds identical in blocks of any size while notes slide all settings")
{
    Song song = notesThrough(lush);
    song.trackGroups[0].effects[0] = Chorus{.sync = true,
        .steps = ChorusSteps{8},
        .depth = ChorusDepth{50},
        .voices = ChorusVoices{3},
        .stereo = ChorusStereo{60},
        .cleanBass = ChorusBass{120},
        .mix = ChorusMix{45}};
    song.masterEffects[2] = Chorus{.speed = ChorusSpeed{40},
        .depth = ChorusDepth{35},
        .voices = ChorusVoices{2},
        .stereo = ChorusStereo{100},
        .warm = true,
        .mix = ChorusMix{50}};

    Automation& automation = song.patterns[0].automation;
    automation[{0, 1}].changes = {{"track.1.send_2", 50.0}, {"effect.2.chorus.depth", 20.0},
        {"effect.2.chorus.voices", 1.0}, {"effect.2.chorus.mix", 100.0},
        {"group.1.effect.1.chorus.clean_bass", 100.0}, {"master.effect.3.chorus.speed_hz", 0.3}};
    automation[{0, 9}] = {.changes = {{"track.1.send_2", 100.0}, {"effect.2.chorus.depth", 95.0},
                              {"effect.2.chorus.voices", 8.0}, {"effect.2.chorus.stereo", 100.0},
                              {"effect.2.chorus.clean_bass", 280.0}, {"effect.2.chorus.warm", std::string("on")},
                              {"effect.2.chorus.sync", std::string("on")}, {"effect.2.chorus.speed_steps", 4.0},
                              {"effect.2.chorus.mix", 60.0}, {"group.1.effect.1.chorus.clean_bass", 400.0},
                              {"group.1.effect.1.chorus.mix", 80.0}, {"master.effect.3.chorus.speed_hz", 4.0},
                              {"master.effect.3.chorus.warm", std::string("off")}},
        .glide = true};
    automation[{0, 13}].changes = {{"effect.2.chorus.on", std::string("off")}};

    const Sound whole = soundOf(song, 16 * step, 512);
    CHECK(soundOf(song, 16 * step, 73) == whole);
    CHECK(soundOf(song, 16 * step, 17) == whole);
}
