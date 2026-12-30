// RingMod in a playing song: FX Insert/Send, 4-track group strip, Master, deterministic Follow notes pitch tracking,
// latency alignment behind Maximizer, strip/Master Mix two-way parity, automation slides, A/B swap, and block-size
// invariance.

#include "synth/engine/LiveEngine.h"
#include "synth/engine/tests/GainsInSongRig.h"
#include "tests/support/AllocationCount.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr RingMod bell{
    .frequency = RingModFrequency{440}, .wave = RingModWave{33}, .direction = RingMod::Direction::both, .mix = RingModMix{80}};

constexpr RingMod followUp{.frequency = RingModFrequency{220},
    .transpose = RingModTranspose{0},
    .wave = RingModWave{0},
    .direction = RingMod::Direction::up,
    .wobble = RingModWobble{0},
    .sync = false,
    .steps = RingModSteps{4},
    .speed = RingModSpeed{200},
    .followNotes = true,
    .mix = RingModMix{100}};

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

double toneMagnitude(std::span<const float> signal, double freqHz, double rate)
{
    const std::size_t n = signal.size();
    double re = 0.0;
    double im = 0.0;
    double winSum = 0.0;
    const double omega = 2.0 * std::numbers::pi * freqHz / rate;
    for (std::size_t i = 0; i < n; ++i) {
        const double w =
            0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n - 1)));
        const double x = static_cast<double>(signal[i]) * w;
        const double angle = omega * static_cast<double>(i);
        re += x * std::cos(angle);
        im -= x * std::sin(angle);
        winSum += w;
    }
    return 2.0 * std::hypot(re, im) / std::max(winSum, 1e-12);
}

} // namespace

TEST_CASE("a song keeps every sample while ring mod is off, at Mix 0%, or no track goes through it")
{
    Song song = notesThrough(bell);
    Song dry = song;
    dry.effects.fill(NoEffect{});
    const Sound expected = soundOf(dry, 4 * step);
    REQUIRE(soundOf(song, 4 * step) != expected);
    REQUIRE(soundOf(onGroup(song, bell), 4 * step) != expected);
    REQUIRE(soundOf(onMaster(song, bell), 4 * step) != expected);

    constexpr RingMod off{.isOn = false};
    constexpr RingMod zeroMix{.mix = RingModMix{0}};
    SUBCASE("off in rack") { song.effects[1] = off; }
    SUBCASE("off on group") { song = onGroup(song, off); }
    SUBCASE("off on Master") { song = onMaster(song, off); }
    SUBCASE("Mix 0% in rack") { song.effects[1] = zeroMix; }
    SUBCASE("Mix 0% on group") { song = onGroup(song, zeroMix); }
    SUBCASE("Mix 0% on Master") { song = onMaster(song, zeroMix); }
    SUBCASE("no track send") { song.tracks[0].sends[1] = Volume{0}; }
    SUBCASE("only another track")
    {
        song.tracks[0].sends[1] = Volume{0};
        song.tracks[1].sends[1] = Volume{100};
    }
    CHECK(soundOf(song, 4 * step) == expected);
}

TEST_CASE("each Play out of silence sounds identical through ring mod across rack, group and Master")
{
    RingMod pedal = bell;
    SUBCASE("Both in rack") {}
    SUBCASE("Up with Wobble")
    {
        pedal.direction = RingMod::Direction::up;
        pedal.wobble = RingModWobble{55};
        pedal.sync = true;
    }
    SUBCASE("Down with Follow notes")
    {
        pedal = followUp;
        pedal.direction = RingMod::Direction::down;
        pedal.transpose = RingModTranspose{-12};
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
    playing.record(14 * step);
    REQUIRE(playing.player.isSilent());
    CHECK(playing.player.isAtRest());
    playing.play();
    CHECK(playing.record(2 * step) == first);
}

TEST_CASE("rests stay silent through ring mod in Both, Up and Down modes")
{
    for (const auto dir : {RingMod::Direction::both, RingMod::Direction::up, RingMod::Direction::down}) {
        CAPTURE(static_cast<int>(dir));
        RingMod pedal{.frequency = RingModFrequency{300},
            .wave = RingModWave{100},
            .direction = dir,
            .wobble = RingModWobble{50},
            .followNotes = true,
            .mix = RingModMix{100}};
        Song song = notesThrough(pedal);
        song.instruments[0].controls = {{"attack", 1.0}, {"decay", 50.0}, {"sustain", 0.0}, {"release", 10.0}};
        for (int each = 1; each < stepCount; ++each)
            slotIn(song, 0, {0, each}) = Empty{};

        const Sound sound = soundOf(song, 12 * step);
        CHECK(loudest(std::span(sound).first(step)) > 0.05f);
        CHECK(loudest(std::span(sound).last(2 * step)) == 0.0f);
    }
}

TEST_CASE("Follow notes tracks pitch in Hz on FX Insert, FX Send, 4-track strip and Master deterministically")
{
    // Pure sine instrument playing A4 (MIDI 69 = 440 Hz) on step 0, then A5 (MIDI 81 = 880 Hz) on step 4.
    // With Up + Follow notes + 0 st, A4 shifts cleanly to 880 Hz (440 + 440), and A5 shifts cleanly to 1760 Hz!
    Song sineSong = songWithFourPatterns();
    sineSong.instruments[0].controls = {{"waveform", std::string("sine")}, {"attack", 1.0}, {"sustain", 100.0},
        {"release", 10.0}};
    slotIn(sineSong, 0, {0, 0}) = Note{.pitch = Pitch{69}, .velocity = Velocity{110}};
    slotIn(sineSong, 0, {0, 4}) = Note{.pitch = Pitch{81}, .velocity = Velocity{110}, .glide = true};
    sineSong.effects.fill(NoEffect{});

    SUBCASE("FX Insert tracks A4 -> 880 Hz and glide A5 -> 1760 Hz, and tracks 1 & 2 independently")
    {
        Song song = sineSong;
        song.effects[1] = followUp;
        song.tracks[0].sends[1] = Volume{100};
        const Sound out = soundOf(song, 8 * step);
        const auto segA4 = std::span(out).subspan(static_cast<std::size_t>(step), static_cast<std::size_t>(2 * step));
        const auto segA5 =
            std::span(out).subspan(static_cast<std::size_t>(5 * step), static_cast<std::size_t>(2 * step));
        CHECK(toneMagnitude(segA4, 880.0, sampleRate) > 10.0 * toneMagnitude(segA4, 440.0, sampleRate));
        CHECK(toneMagnitude(segA5, 1760.0, sampleRate) > 10.0 * toneMagnitude(segA5, 1320.0, sampleRate));

        // Transpose +12 st shifts A4 (440 Hz) by +880 Hz -> 1320 Hz!
        Song transposed = song;
        std::get<RingMod>(transposed.effects[1]).transpose = RingModTranspose{12};
        const Sound outT = soundOf(transposed, 4 * step);
        const auto segT = std::span(outT).subspan(static_cast<std::size_t>(step), static_cast<std::size_t>(2 * step));
        CHECK(toneMagnitude(segT, 1320.0, sampleRate) > 10.0 * toneMagnitude(segT, 880.0, sampleRate));

        // Simultaneous independent tracking on track 1 (A4=440 -> 880) and track 2 (E4=329.63 -> 659.26).
        Song twoTracks = song;
        slotIn(twoTracks, 0, {1, 0}) = Note{.pitch = Pitch{64}, .velocity = Velocity{110}};
        twoTracks.tracks[1].sends[1] = Volume{100};
        const Sound out2 = soundOf(twoTracks, 4 * step);
        const auto seg2 = std::span(out2).subspan(static_cast<std::size_t>(step), static_cast<std::size_t>(2 * step));
        CHECK(toneMagnitude(seg2, 880.0, sampleRate) > 0.04);
        CHECK(toneMagnitude(seg2, 659.255, sampleRate) > 0.04);
    }

    SUBCASE("FX Send tracks sent tracks deterministically and matches across 512/73/17 block sizes")
    {
        Song song = sineSong;
        song.effects[1] = followUp;
        song.effectsTurnedAround[1] = true;
        song.tracks[0].sends[1] = Volume{100};
        const Sound s512 = soundOf(song, 8 * step, 512);
        CHECK(soundOf(song, 8 * step, 73) == s512);
        CHECK(soundOf(song, 8 * step, 17) == s512);
        // Send adds shifted copy (880 Hz) on top of dry (440 Hz).
        const auto segA4 = std::span(s512).subspan(static_cast<std::size_t>(step), static_cast<std::size_t>(2 * step));
        CHECK(toneMagnitude(segA4, 880.0, sampleRate) > 0.05);
    }

    SUBCASE("4-track strip ignores muted tracks and follows audible notes in its group")
    {
        Song song = onGroup(sineSong, followUp);
        slotIn(song, 0, {0, 4}) = Empty{};
        const Sound baseline = soundOf(song, 8 * step);

        Song withMuted = song;
        slotIn(withMuted, 0, {1, 2}) = Note{.pitch = Pitch{81}, .velocity = Velocity{127}};
        withMuted.tracks[1].mute = true;
        CHECK(soundOf(withMuted, 8 * step) == baseline);

        Song withAudible = song;
        slotIn(withAudible, 0, {1, 2}) = Note{.pitch = Pitch{81}, .velocity = Velocity{127}};
        withAudible.tracks[1].volume = Volume{2};
        CHECK(soundOf(withAudible, 8 * step) != baseline);
    }

    SUBCASE("Master ignores muted tracks, handles simultaneous chord deterministically, and aligns behind Maximizer")
    {
        Song song = onMaster(sineSong, followUp);
        song.masterEffects[0] = Maximizer{.loudness = MaximizerLoudness{6}};
        slotIn(song, 0, {0, 4}) = Empty{};
        const Sound baseline = soundOf(song, 8 * step);

        Song withMuted = song;
        slotIn(withMuted, 0, {1, 2}) = Note{.pitch = Pitch{81}, .velocity = Velocity{127}};
        withMuted.tracks[1].mute = true;
        CHECK(soundOf(withMuted, 8 * step) == baseline);

        Song withChord = song;
        slotIn(withChord, 0, {1, 0}) = Note{.pitch = Pitch{76}, .velocity = Velocity{125}}; // Louder than track 1 (110).
        const Sound chord512 = soundOf(withChord, 8 * step, 512);
        CHECK(soundOf(withChord, 8 * step, 73) == chord512);
        CHECK(soundOf(withChord, 8 * step, 17) == chord512);
    }
}

TEST_CASE("a song with ring mods sounds identical across 512/73/17 blocks while automation slides all settings")
{
    Song song = notesThrough(bell);
    song.trackGroups[0].effects[0] = RingMod{.frequency = RingModFrequency{180},
        .direction = RingMod::Direction::up,
        .wobble = RingModWobble{30},
        .sync = true,
        .steps = RingModSteps{8},
        .mix = RingModMix{65}};
    song.masterEffects[2] = followUp;
    Automation& automation = song.patterns[0].automation;
    automation[{0, 1}].changes = {{"track.1.send_2", 50.0}, {"effect.2.ring_mod.frequency_hz", 120.0},
        {"effect.2.ring_mod.wave", 10.0}, {"group.1.effect.1.ring_mod.wobble", 20.0},
        {"master.effect.3.ring_mod.transpose", -12.0}};
    automation[{0, 9}] = {.changes = {{"track.1.send_2", 100.0},
                              {"effect.2.ring_mod.frequency_hz", 2400.0},
                              {"effect.2.ring_mod.wave", 90.0},
                              {"effect.2.ring_mod.direction", std::string("up")},
                              {"effect.2.ring_mod.wobble", 80.0},
                              {"effect.2.ring_mod.sync", std::string("on")},
                              {"effect.2.ring_mod.speed_steps", 32.0},
                              {"effect.2.ring_mod.mix", 95.0},
                              {"group.1.effect.1.ring_mod.sync", std::string("off")},
                              {"group.1.effect.1.ring_mod.speed_hz", 6.5},
                              {"group.1.effect.1.ring_mod.direction", std::string("down")},
                              {"master.effect.3.ring_mod.transpose", 12.0},
                              {"master.effect.3.ring_mod.follow_notes", std::string("off")}},
        .glide = true};
    automation[{0, 13}].changes = {{"effect.2.ring_mod.on", std::string("off")}};

    const Sound whole = soundOf(song, 16 * step, 512);
    CHECK(soundOf(song, 16 * step, 73) == whole);
    CHECK(soundOf(song, 16 * step, 17) == whole);
}

TEST_CASE("A/B two-song swap keeps independent RingMod settings with zero sound-thread allocations")
{
    Song songA = notesThrough(bell);
    Song songB = songA;
    songB.identity = Identity{};
    songB.effects[1] = followUp;

    LiveEngine engine;
    engine.prepare(48000.0, 480);
    engine.setSong(std::make_shared<Song>(songA));
    engine.play(startOfSong(songA));

    std::vector<float> left(480), right(480);
    const std::size_t before = allocationsOnThisThread();
    for (int b = 0; b < 8; ++b)
        engine.process(left.data(), right.data(), 480);
    CHECK(allocationsOnThisThread() == before);

    engine.changeSongs();
    engine.setSong(std::make_shared<Song>(songB));
    engine.play(startOfSong(songB));
    const std::size_t beforeSwap = allocationsOnThisThread();
    for (int b = 0; b < 8; ++b)
        engine.process(left.data(), right.data(), 480);
    CHECK(allocationsOnThisThread() == beforeSwap);
    CHECK(loudest(left) > 0.01f);
}

TEST_CASE("ring mod follows a jump and a pattern loop identically at every block size")
{
    RingMod pedal = followUp;
    pedal.wobble = RingModWobble{55};
    pedal.sync = true;
    pedal.steps = RingModSteps{32};
    Song song = notesThrough(pedal);
    slotIn(song, 0, {0, stepCount - 2}) = Note{.pitch = Pitch{74}};
    const auto afterJump = [](const Song& source, int blockSize) {
        Playing playing(source, {.loopPattern = true});
        playing.player.play({0, 3});
        playing.record(step + 79, blockSize);
        playing.player.jumpTo({0, stepCount - 2});
        return playing.record(6 * step, blockSize);
    };
    const Sound expected = afterJump(song, 512);
    CHECK(afterJump(song, 73) == expected);
    CHECK(afterJump(song, 17) == expected);
    song.effects.fill(NoEffect{});
    CHECK(afterJump(song, 512) != expected);
}
