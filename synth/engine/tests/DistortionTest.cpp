// Distortion in a playing song: FX Insert/Send, 4-track group strip, Master, Shoot/Roll pinball phaser,
// latency alignment behind Maximizer, arpeggio grid starts, automation slides, and block-size invariance.

#include "synth/engine/LiveEngine.h"
#include "synth/engine/tests/GainsInSongRig.h"
#include "tests/support/AllocationCount.h"

#include <algorithm>
#include <cmath>
#include <span>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr Distortion crunch{
    .gain = DistortionGain{75}, .scoop = DistortionScoop{40}, .sweetSpot = DistortionSweetSpot{700}};

constexpr Distortion pinballShoot{.gain = DistortionGain{72},
    .scoop = DistortionScoop{35},
    .sweetSpot = DistortionSweetSpot{525},
    .magic = DistortionMagic{80},
    .ball = Distortion::Ball::shoot,
    .sync = true,
    .steps = DistortionSteps{8},
    .speed = DistortionSpeed{15}};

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
    Distortion pedal = crunch;
    SUBCASE("piece 1 in the rack") {}
    SUBCASE("piece 1 on a group") { pedal = crunch; }
    SUBCASE("shoot in the rack") { pedal = pinballShoot; }
    SUBCASE("roll in the rack")
    {
        pedal = pinballShoot;
        pedal.ball = Distortion::Ball::roll;
    }

    Song song = notesThrough(pedal);
    SUBCASE("in the rack") {}
    SUBCASE("on a group") { song = onGroup(song, pedal); }
    SUBCASE("on Master") { song = onMaster(song, pedal); }
    Playing playing(song);
    playing.play();
    const Sound first = playing.record(2 * step);
    playing.record(1234);
    playing.player.stop();
    playing.record(12 * step);
    REQUIRE(playing.player.isSilent());
    CHECK(playing.player.isAtRest());
    playing.play();
    CHECK(playing.record(2 * step) == first);
}

TEST_CASE("rests stay silent through distortion at full gain and full magic")
{
    Song song = notesThrough(Distortion{.gain = DistortionGain{100},
        .scoop = DistortionScoop{-100},
        .magic = DistortionMagic{100},
        .ball = Distortion::Ball::shoot});
    song.instruments[0].controls = {{"attack", 1.0}, {"decay", 50.0}, {"sustain", 0.0}, {"release", 10.0}};
    for (int each = 1; each < stepCount; ++each)
        slotIn(song, 0, {0, each}) = Empty{};
    SUBCASE("in the rack") {}
    SUBCASE("on a group") { song = onGroup(song, std::get<Distortion>(song.effects[1])); }
    SUBCASE("on Master") { song = onMaster(song, std::get<Distortion>(song.effects[1])); }

    const Sound sound = soundOf(song, 10 * step);
    CHECK(loudest(std::span(sound).first(step)) > 0.05f);
    CHECK(loudest(std::span(sound).last(2 * step)) == 0.0f);
}

TEST_CASE("shoot differs from roll and reacts to audible tracks on FX Insert, FX Send, group strip, and Master")
{
    Distortion roll = pinballShoot;
    roll.ball = Distortion::Ball::roll;

    Song base = notesThrough(pinballShoot);
    SUBCASE("FX Insert")
    {
        Song asRoll = base;
        asRoll.effects[1] = roll;
        CHECK(soundOf(base, 8 * step) != soundOf(asRoll, 8 * step));
    }
    SUBCASE("FX Send")
    {
        base.effectsTurnedAround[1] = true;
        Song asRoll = base;
        asRoll.effects[1] = roll;
        CHECK(soundOf(base, 8 * step) != soundOf(asRoll, 8 * step));
    }
    SUBCASE("4-track strip ignores muted tracks and hears audible tracks in its group")
    {
        Song groupSong = onGroup(base, pinballShoot);
        for (int s = 1; s < stepCount; ++s)
            slotIn(groupSong, 0, {0, s}) = Empty{};
        const Sound baseline = soundOf(groupSong, 8 * step);

        // A muted track 2 starting a note on step 2 must NOT trigger a phantom bounce on group 1.
        Song withMutedTrigger = groupSong;
        slotIn(withMutedTrigger, 0, {1, 2}) = Note{.pitch = Pitch{60}, .velocity = Velocity{127}};
        withMutedTrigger.tracks[1].mute = true;
        CHECK(soundOf(withMutedTrigger, 8 * step) == baseline);

        // An audible track 2 starting a quiet note on step 2 DOES trigger group 1's pedal.
        Song withAudibleTrigger = groupSong;
        slotIn(withAudibleTrigger, 0, {1, 2}) = Note{.pitch = Pitch{60}, .velocity = Velocity{127}};
        withAudibleTrigger.tracks[1].volume = Volume{1};
        CHECK(soundOf(withAudibleTrigger, 8 * step) != baseline);
    }
    SUBCASE("Master ignores muted tracks and handles simultaneous chord notes deterministically")
    {
        Song masterSong = onMaster(base, pinballShoot);
        for (int s = 1; s < stepCount; ++s)
            slotIn(masterSong, 0, {0, s}) = Empty{};
        const Sound baseline = soundOf(masterSong, 8 * step);

        Song withMuted = masterSong;
        slotIn(withMuted, 0, {1, 2}) = Note{.pitch = Pitch{64}, .velocity = Velocity{127}};
        withMuted.tracks[1].mute = true;
        CHECK(soundOf(withMuted, 8 * step) == baseline);

        Song withChord = masterSong;
        slotIn(withChord, 0, {1, 0}) = Note{.pitch = Pitch{64}, .velocity = Velocity{120}};
        const Sound chord512 = soundOf(withChord, 8 * step, 512);
        CHECK(soundOf(withChord, 8 * step, 73) == chord512);
        CHECK(soundOf(withChord, 8 * step, 17) == chord512);
    }
}

TEST_CASE("shoot behind a Maximizer on Master and with arpeggiated notes stays bit-exact across block sizes")
{
    Song song = notesThrough(pinballShoot);
    song.effects.fill(NoEffect{});
    song.masterEffects[0] = Maximizer{.loudness = MaximizerLoudness{12}};
    song.masterEffects[1] = pinballShoot;
    Note arpNote{.pitch = Pitch{48}, .velocity = Velocity{120}};
    ArpPitches pitches;
    pitches.set(0, 0);
    pitches.set(1, 7);
    pitches.set(2, 12);
    arpNote.arp = pitches;
    slotIn(song, 0, {0, 0}) = arpNote;
    slotIn(song, 0, {0, 4}) = Note{.pitch = Pitch{55}, .velocity = Velocity{90}, .glide = true};

    const Sound whole = soundOf(song, 12 * step, 512);
    CHECK(soundOf(song, 12 * step, 73) == whole);
    CHECK(soundOf(song, 12 * step, 17) == whole);
}

TEST_CASE("a song with distortions sounds identical in blocks of any size while notes slide all settings")
{
    Song song = notesThrough(pinballShoot);
    song.trackGroups[0].effects[0] = Distortion{.gain = DistortionGain{40},
        .scoop = DistortionScoop{50},
        .magic = DistortionMagic{70},
        .ball = Distortion::Ball::roll};
    song.masterEffects[2] = Distortion{.gain = DistortionGain{30},
        .sweetSpot = DistortionSweetSpot{1500},
        .magic = DistortionMagic{65},
        .ball = Distortion::Ball::shoot};
    Automation& automation = song.patterns[0].automation;
    automation[{0, 1}].changes = {{"track.1.send_2", 40.0}, {"effect.2.distortion.gain", 20.0},
        {"effect.2.distortion.magic", 30.0}, {"group.1.effect.1.distortion.scoop", -50.0},
        {"master.effect.3.distortion.sweet_spot", 300.0}};
    automation[{0, 9}] = {.changes = {{"track.1.send_2", 100.0}, {"effect.2.distortion.gain", 95.0},
                              {"effect.2.distortion.bass", 80.0}, {"effect.2.distortion.treble", 30.0},
                              {"effect.2.distortion.scoop", 75.0}, {"effect.2.distortion.sweet_spot", 2400.0},
                              {"effect.2.distortion.volume", -4.5}, {"effect.2.distortion.magic", 95.0},
                              {"effect.2.distortion.ball", std::string("roll")},
                              {"effect.2.distortion.sync", std::string("off")},
                              {"effect.2.distortion.speed_hz", 4.5},
                              {"group.1.effect.1.distortion.scoop", 80.0},
                              {"group.1.effect.1.distortion.ball", std::string("shoot")},
                              {"master.effect.3.distortion.gain", 85.0},
                              {"master.effect.3.distortion.sweet_spot", 2800.0},
                              {"master.effect.3.distortion.speed_steps", 4.0}},
        .glide = true};
    automation[{0, 13}].changes = {{"effect.2.distortion.on", std::string("off")}};

    const Sound whole = soundOf(song, 16 * step, 512);
    CHECK(soundOf(song, 16 * step, 73) == whole);
    CHECK(soundOf(song, 16 * step, 17) == whole);
}

TEST_CASE("watchBumperHits reports Shoot hits across rack Insert/Send, group strip and Master with zero audio allocations")
{
    const auto runWith = [](Song song, std::size_t place) {
        LiveEngine engine;
        engine.prepare(48000.0, 480);
        engine.setSong(std::make_shared<Song>(song));
        engine.play(startOfSong(song));
        std::vector<float> left(480), right(480);
        const auto render = [&](int blocks) {
            for (int b = 0; b < blocks; ++b)
                engine.process(left.data(), right.data(), 480);
        };
        // Unwatched: always 0.
        render(12);
        CHECK(engine.bumperHitsNow()[place].hits == BumperCounts{});

        engine.watchBumperHits(true);
        const std::size_t before = allocationsOnThisThread();
        render(20);
        CHECK(allocationsOnThisThread() == before);
        const auto hits = engine.bumperHitsNow()[place].hits;
        engine.watchBumperHits(false);
        CHECK(engine.bumperHitsNow()[place].hits == BumperCounts{});
        return hits[0] + hits[1] + hits[2];
    };

    Song insertSong = notesThrough(pinballShoot);
    CHECK(runWith(insertSong, 1) > 0);

    Song sendSong = insertSong;
    sendSong.effectsTurnedAround[1] = true;
    CHECK(runWith(sendSong, 1) > 0);

    Song groupSong = onGroup(insertSong, pinballShoot);
    CHECK(runWith(groupSong, static_cast<std::size_t>(firstPlaceOf(Rack::group1))) > 0);

    Song masterSong = onMaster(insertSong, pinballShoot);
    CHECK(runWith(masterSong, static_cast<std::size_t>(firstPlaceOf(Rack::master) + 1)) > 0);

    // Roll mode and switched-off Distortion report 0 hits.
    Distortion roll = pinballShoot;
    roll.ball = Distortion::Ball::roll;
    CHECK(runWith(notesThrough(roll), 1) == 0);

    Distortion off = pinballShoot;
    off.isOn = false;
    CHECK(runWith(notesThrough(off), 1) == 0);
}
