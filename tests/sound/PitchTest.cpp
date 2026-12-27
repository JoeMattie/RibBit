// Every note is in tune, and glides take the right way in the right time.
// The limits come from "Testing without ears" in docs/spec/synth-proposal.md.

#include "tests/sound/Measuring.h"
#include "tests/sound/Tape.h"
#include "tests/sound/ThreadCheck.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>

using namespace iconsequence;

namespace {

constexpr int c2 = 60;
constexpr int g2 = 67;

/// A note on step 1 and a glide note on step 3, so that the glide starts on a whole beat's half.
Song songWithGlide(int beatsPerMinute, double glideSteps)
{
    Song song = songWith({sine({{"glide_time", glideSteps}})});
    song.tempo = Tempo{beatsPerMinute};
    write(song, {0, 0}, Note{.pitch = Pitch{c2}});
    write(song, {0, 2}, Note{.pitch = Pitch{g2}, .glide = true});
    return song;
}

double stepSeconds(int beatsPerMinute)
{
    return 60.0 / beatsPerMinute / 4;
}

/// Works out from the number of cycles how long a slide from C-2 to G-2 took, if it was a straight line.
double slideSeconds(const Tape& tape, double slideStart, double from, double to)
{
    const double low = hertzOfNote(c2);
    const double high = hertzOfNote(g2);
    const double cycles
        = cyclesBetween(tape.left, from * tape.sampleRate, to * tape.sampleRate);
    return (low * (slideStart - from) + high * (to - slideStart) - cycles) / ((high - low) / 2);
}

/// The thread check is about a hundred times slower and has a time limit, and all of this runs on one thread. So
/// there, these tests try every seventh note.
constexpr int notesApart = IS_THREAD_CHECK ? 7 : 1;

/// The waves that have a pitch. The other three are noise. Four pulses have tables of their own, and the rest are made
/// of a saw.
const std::array<std::string, 19> wavesWithPitch{"sine", "triangle", "stair_triangle", "saw", "stair_saw", "pulse 50",
    "pulse 25", "pulse 12.5", "pulse 6.25", "pulse 5", "pulse 11.3", "pulse 37", "pulse 49.9", "bump", "organ", "chime",
    "voice", "tear", "metal"};

/// Each of them has a table of its own for every width.
const std::array<std::string, 11> bentWaves{
    "sine", "triangle", "stair_triangle", "saw", "stair_saw", "bump", "organ", "chime", "voice", "tear", "metal"};
const std::array<std::string, 4> widthsOfBentWaves{" 5", " 12.5", " 25", " 41.7"};

void checkStrayTones(const std::string& wave, int note, double sampleRate)
{
    CAPTURE(wave);
    CAPTURE(note);
    CAPTURE(sampleRate);
    Tape tape(songWith({withWave(wave)}), sampleRate);
    tape.player.sound(0, Note{.pitch = Pitch{note}});
    tape.record(40000);
    const bool isMetal = wave.starts_with("metal"); // Its loop lasts two cycles of the note.
    const double hertz = hertzOfNote(note) / (isMetal ? 2 : 1);
    CHECK(strayTones(tape.part(7000, 32768), hertz, sampleRate) < (isMetal ? -60 : -80));
}

} // namespace

TEST_CASE("all 85 notes are in tune within half a cent, as a sine and as the starting sound")
{
    for (const Settings& settings : {sine(), Settings{}})
        for (const double sampleRate : {44100.0, 96000.0})
            for (int note = Pitch::lowest; note <= Pitch::highest; note += sampleRate == 44100 ? notesApart : 7) {
                CAPTURE(sampleRate);
                CAPTURE(note);
                Tape tape(songWith({settings}), sampleRate);
                tape.player.sound(0, Note{.pitch = Pitch{note}});
                tape.recordSeconds(0.4);
                const double hertz = hertzIn(tape.part(tape.framesIn(0.05), tape.length()), sampleRate);
                REQUIRE(hertz > 0);
                CHECK(std::abs(centsBetween(hertz, hertzOfNote(note))) < 0.5);
            }
}

// All waves on all notes at both sample rates are 3,230 sounds, too many for every run. So every run tries all 85
// notes twice: with Saw, which has every harmonic and so shows a mistake on any note, and with the waves taking
// turns. Then it tries every wave on the highest note. The next test tries the rest.
TEST_CASE("notes bring in no tones that do not belong to them, down to 80 dB below the loudest")
{
    for (int note = Pitch::lowest; note <= Pitch::highest; note += notesApart) {
        checkStrayTones("saw", note, 44100);
        checkStrayTones(wavesWithPitch[static_cast<std::size_t>(note) % wavesWithPitch.size()], note, 48000);
    }
    for (const std::string& wave : wavesWithPitch)
        checkStrayTones(wave, Pitch::highest, 44100);
}

// All tones of a wave that is an octave too high belong to the right note as well, so the tests above let it pass.
// But then none of them is a stray for the higher note.
TEST_CASE("no wave sounds twice or three times as high as its note")
{
    for (const std::string& wave : wavesWithPitch)
        for (int note = Pitch::lowest; note <= 96; note += 12 * notesApart) {
            CAPTURE(wave);
            CAPTURE(note);
            Tape tape(songWith({withWave(wave)}));
            tape.player.sound(0, Note{.pitch = Pitch{note}});
            tape.record(40000);
            const double hertz = hertzOfNote(note) / (wave == "metal" ? 2 : 1); // Its loop lasts two cycles.
            for (const int times : {2, 3}) {
                CAPTURE(times);
                CHECK(strayTones(tape.part(7000, 32768), times * hertz, tape.sampleRate) > -40);
            }
        }
}

// All of them are 7,480 sounds. So every run tries each wave at each width on one note, and on the highest one.
TEST_CASE("a wave of any width brings in no stray tones either")
{
    int note = Pitch::lowest;
    for (const std::string& wave : bentWaves)
        for (const std::string& width : widthsOfBentWaves) {
            checkStrayTones(wave + width, note, note % 2 == 0 ? 44100 : 48000);
            checkStrayTones(wave + width, Pitch::highest, note % 2 == 0 ? 48000 : 44100);
            note = Pitch::lowest + (note - Pitch::lowest + 23) % (Pitch::highest - Pitch::lowest + 1);
        }
}

// Run them by hand after a change to the waves, in a release build: sound_tests --no-skip -tc="every wave*"
TEST_CASE("every wave of any width brings in no stray tones on any note" * doctest::skip())
{
    for (const std::string& wave : bentWaves)
        for (const std::string& width : widthsOfBentWaves)
            for (int note = Pitch::lowest; note <= Pitch::highest; ++note)
                for (const double sampleRate : {44100.0, 48000.0})
                    checkStrayTones(wave + width, note, sampleRate);
}

TEST_CASE("every wave brings in no stray tones on any note" * doctest::skip())
{
    for (const std::string& wave : wavesWithPitch)
        for (int note = Pitch::lowest; note <= Pitch::highest; ++note)
            for (const double sampleRate : {44100.0, 48000.0})
                checkStrayTones(wave, note, sampleRate);
}

TEST_CASE("the octaves have the right names: C-0 is the lowest note and A-2 is 440 Hz")
{
    CHECK(Pitch::lowest == 36);
    CHECK(Pitch::highest == 120);
    CHECK(hertzOfNote(69) == closeTo(440, 1e-9));
    CHECK(hertzOfNote(Pitch::lowest) == closeTo(65.406, 0.0001));
}

TEST_CASE("a glide goes in a straight line in Hz, at a steady level")
{
    Tape tape(songWithGlide(120, 4));
    tape.player.play(startOfSong(tape.song));
    tape.recordSeconds(1.2);

    const double start = 2 * stepSeconds(120);
    const double length = 4 * stepSeconds(120);
    for (const double share : {0.25, 0.5, 0.75}) {
        CAPTURE(share);
        const double middle = start + share * length;
        const double hertz = hertzIn(tape.part(tape.framesIn(middle - 0.04), tape.framesIn(0.08)), tape.sampleRate);
        const double wanted = std::lerp(hertzOfNote(c2), hertzOfNote(g2), share);
        CHECK(std::abs(hertz / wanted - 1) < 0.005);
        const double level = rmsOf(tape.part(tape.framesIn(middle - 0.04), tape.framesIn(0.08)));
        const double levelBefore = rmsOf(tape.part(tape.framesIn(start - 0.1), tape.framesIn(0.08)));
        CHECK(std::abs(decibels(level / levelBefore)) < 0.1);
    }
}

TEST_CASE("a glide lasts its number of steps at every tempo, within a millisecond")
{
    for (const int beatsPerMinute : {40, 97, 120, 280})
        for (const double steps : {0.25, 1.0, 4.0, 16.0}) {
            CAPTURE(beatsPerMinute);
            CAPTURE(steps);
            Tape tape(songWithGlide(beatsPerMinute, steps));
            const double start = 2 * stepSeconds(beatsPerMinute);
            const double length = steps * stepSeconds(beatsPerMinute);
            tape.player.play(startOfSong(tape.song));
            tape.recordSeconds(start + length + 0.1);
            CHECK(std::abs(slideSeconds(tape, start, start * 0.5, start + length + 0.05) - length) < 0.001);
        }
}

TEST_CASE("shuffle moves the notes but does not make a glide longer or shorter")
{
    Song song = songWith({sine({{"glide_time", 4.0}})});
    song.shuffle = Shuffle{50};
    write(song, {0, 0}, Note{.pitch = Pitch{c2}});
    write(song, {0, 1}, Note{.pitch = Pitch{g2}, .glide = true});
    Tape tape(song);
    tape.player.play(startOfSong(song));
    tape.recordSeconds(1.0);
    const double start = 1.25 * stepSeconds(120); // Every second step is late by the shuffle, 50 of 200 ticks.
    CHECK(std::abs(slideSeconds(tape, start, 0.05, 0.9) - 4 * stepSeconds(120)) < 0.001);
}

TEST_CASE("a tempo change halfway through a glide makes the rest of it faster")
{
    Song song = songWithGlide(120, 8);
    Tape tape(song);
    tape.player.play(startOfSong(song));
    const double start = 2 * stepSeconds(120);
    tape.recordSeconds(start + 4 * stepSeconds(120));
    song.tempo = Tempo{240};
    tape.change(song);
    tape.recordSeconds(4 * stepSeconds(240) + 0.1);

    // Half of the slide at each tempo. Each half has the average pitch of its own part of the line.
    const double low = hertzOfNote(c2);
    const double high = hertzOfNote(g2);
    const double first = 4 * stepSeconds(120);
    const double second = 4 * stepSeconds(240);
    const double slide = (low * 3 + high) / 4 * first + (low + high * 3) / 4 * second;
    const double wanted = low * (start - 0.1) + slide + high * 0.05;
    const double cycles = cyclesBetween(
        tape.left, 0.1 * tape.sampleRate, (start + first + second + 0.05) * tape.sampleRate);
    // As far as a slide that ends a millisecond early or late. Half of the way was left when the tempo changed.
    CHECK(std::abs(cycles - wanted) < (high - low) / 4 * 0.001);

    // It also stays on its line, and does not wait and then jump.
    for (const double share : {0.25, 0.5, 0.75}) {
        CAPTURE(share);
        const double middle = start + first + share * second;
        const double hertz = hertzIn(tape.part(tape.framesIn(middle - 0.02), tape.framesIn(0.04)), tape.sampleRate);
        CHECK(std::abs(hertz / std::lerp(low, high, 0.5 + share / 2) - 1) < 0.005);
    }
}

TEST_CASE("a glide note keeps the sounding instrument, and with nothing held it is a normal note")
{
    Song song = songWith({sine({{"glide_time", 1.0}}), {{"glide_time", 16.0}}});
    const Note first{.pitch = Pitch{c2}};
    write(song, {0, 0}, first);
    write(song, {0, 2}, Note{.pitch = Pitch{g2}, .instrument = InstrumentNumber{2}, .glide = true});
    Tape other(song);
    other.player.play(startOfSong(song));
    other.recordSeconds(0.8);

    write(song, {0, 2}, Note{.pitch = Pitch{g2}, .glide = true});
    Tape same(song);
    same.player.play(startOfSong(song));
    same.recordSeconds(0.8);
    CHECK(std::ranges::equal(other.left, same.left)); // Without printing 35,000 numbers.
    CHECK(loudestIn(same.left) > 0.1);

    for (const bool glide : {false, true}) {
        Song alone = songWith({sine()});
        write(alone, {0, 0}, first);
        write(alone, {0, 1}, Stop{});
        write(alone, {0, 4}, Note{.pitch = Pitch{g2}, .glide = glide});
        Tape tape(alone);
        tape.player.play(startOfSong(alone));
        tape.recordSeconds(0.9);
        const double hertz = hertzIn(tape.part(tape.framesIn(0.51), tape.framesIn(0.05)), tape.sampleRate);
        CHECK(std::abs(centsBetween(hertz, hertzOfNote(g2))) < 2);
    }
}
