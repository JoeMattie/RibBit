// The Length of a sound lets a note go by itself. Every test compares it with the same note without a Length that
// is let go on the sample which the spec names. The rules are under "What happens when" in
// docs/spec/synth-proposal.md.

#include "tests/sound/Measuring.h"
#include "tests/sound/Tape.h"
#include "tests/sound/ThreadCheck.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr Note c2{.pitch = Pitch{60}};
constexpr int ticksInStep = 200;

/// The sample on which something is due that comes this many ticks after the start of the song. Of two that are as
/// near, the later one counts.
int sampleAt(std::int64_t ticks, int beatsPerMinute, int sampleRate)
{
    const std::int64_t ticksInMinute = std::int64_t{beatsPerMinute} * 4 * ticksInStep;
    return static_cast<int>((2 * ticks * sampleRate * 60 + ticksInMinute) / (2 * ticksInMinute));
}

/// A sound with some of everything that goes on by itself in a note.
Settings lively(Settings others = {})
{
    others.insert({{"release", 80.0}, {"attack", 5.0}, {"decay", 200.0}, {"sustain", 60.0}, {"lfo_target", "cutoff"},
        {"lfo_amount", 40.0}, {"lfo_hz", 7.0}, {"cutoff", 3000.0}, {"sweep_to_pitch", 12.0}, {"chord", "minor"}});
    return others;
}

Settings withSteps(const std::string& steps)
{
    return lively({{"length_sync", "on"}, {"length_steps", steps}});
}

Settings withMilliseconds(double milliseconds)
{
    return lively({{"length_ms", milliseconds}});
}

/// A note that is held for so many samples, in a sound without a Length.
Tape heldFor(int heldFrames, int frames, int sampleRate = 44100, const Settings& settings = lively())
{
    Tape tape(songWith({settings}), sampleRate);
    tape.player.sound(0, c2);
    tape.record(std::min(heldFrames, frames));
    tape.player.letGo(0);
    tape.record(std::max(0, frames - heldFrames));
    return tape;
}

Tape playedSong(const Song& song, int frames, int sampleRate = 44100, int blockFrames = 512)
{
    Tape tape(song, sampleRate);
    tape.player.play(startOfSong(song));
    tape.record(frames, blockFrames);
    return tape;
}

Song withInstrument(Song song, const Settings& settings)
{
    song.instruments[0].controls = settings;
    return song;
}

/// The same note in a sound without a Length, for a note whose knob is turned at this sample. Turning any control
/// begins a new stretch of smoothing, so here the knob is turned as well, to a Length that is never over.
Tape heldAndTurned(int turnFrame, int heldFrames, int frames)
{
    Tape tape(songWith({lively()}));
    tape.player.sound(0, c2);
    const auto recordUntil = [&](int frame) { tape.record(frame - tape.length()); };
    const auto turn = [&] {
        recordUntil(turnFrame);
        tape.change(withInstrument(tape.song, withMilliseconds(9000)));
    };
    const bool isTurnedFirst = turnFrame <= heldFrames;
    if (isTurnedFirst)
        turn();
    recordUntil(heldFrames);
    tape.player.letGo(0);
    if (!isTurnedFirst)
        turn();
    recordUntil(frames);
    return tape;
}

/// The first sample that differs, or -1. A number says more than two long lists.
int firstDifference(const Tape& one, const Tape& other)
{
    for (const auto side : {&Tape::left, &Tape::right}) {
        const auto [here, there] = std::ranges::mismatch(one.*side, other.*side);
        if (here != (one.*side).end() || there != (other.*side).end())
            return static_cast<int>(here - (one.*side).begin());
    }
    return -1;
}

} // namespace

TEST_CASE("a Length in milliseconds lets a pressed note go on its sample, or on the next one")
{
    for (const int sampleRate : {44100, 48000})
        for (const double milliseconds : {10.0, 12.34, 100.0, 333.3}) {
            CAPTURE(sampleRate);
            CAPTURE(milliseconds);
            Tape tape(songWith({withMilliseconds(milliseconds)}), sampleRate);
            tape.player.sound(0, c2);
            tape.record(sampleRate / 2);
            const auto held = static_cast<int>(std::ceil(milliseconds * sampleRate / 1000));
            CHECK(firstDifference(tape, heldFor(held, sampleRate / 2, sampleRate)) == -1);
        }
}

TEST_CASE("a Length in steps lets a note of the song go where the steps say, at every tempo and shuffle")
{
    const std::vector<std::pair<std::string, int>> lengths{
        {"0.1_steps", 20}, {"0.7_steps", 140}, {"1_steps", 200}, {"1.9_steps", 380}, {"3_steps", 600}};
    constexpr int tempos[]{97, 40, 133, 280};
    constexpr std::size_t tempoCount = IS_THREAD_CHECK ? 1 : std::size(tempos);
    for (const int tempo : std::span(tempos).first(tempoCount))
        for (const int shuffle : {0, 33, 100})
            for (const int step : {1, 2})
                for (const auto& length : lengths) {
                    CAPTURE(tempo);
                    CAPTURE(shuffle);
                    CAPTURE(step);
                    CAPTURE(length.first);
                    Song song = songWith({withSteps(length.first)});
                    song.tempo = Tempo{tempo};
                    song.shuffle = Shuffle{shuffle};
                    write(song, {0, step}, c2);
                    const std::int64_t place = step * ticksInStep + (step % 2 == 1 ? shuffle : 0);
                    const int start = sampleAt(place, tempo, 44100);
                    const int held = sampleAt(place + length.second, tempo, 44100) - start;
                    const int frames = held + 2000;

                    const Tape tape = playedSong(song, start + frames);
                    const Tape wanted = heldFor(held, frames);
                    CHECK(loudestIn(tape.part(0, start)) == 0);
                    CHECK(std::ranges::equal(tape.part(start, frames), wanted.left));
                }
}

TEST_CASE("a Length of whole steps sounds exactly like a stop there, also when the tempo changes on the way")
{
    for (const int newTempo : {120, 61, 233}) {
        CAPTURE(newTempo);
        Song song = songWith({withSteps("6_steps")});
        write(song, {0, 1}, c2);
        write(song, {0, 9}, c2);
        Song stopped = withInstrument(song, lively());
        write(stopped, {0, 7}, Stop{});
        write(stopped, {0, 15}, Stop{});
        std::vector<Tape> tapes;
        for (const Song& each : {song, stopped}) {
            Tape& tape = tapes.emplace_back(each);
            tape.player.play(startOfSong(each));
            tape.record(17001);
            Song faster = each;
            faster.tempo = Tempo{newTempo};
            tape.change(faster);
            tape.record(9000);
            tape.change(each);
            tape.recordSeconds(2);
        }
        CHECK(firstDifference(tapes[0], tapes[1]) == -1);
    }
}

TEST_CASE("a row of glide notes is one long sound with a Length of 1 step, and new notes with 0.9 steps")
{
    for (const int tempo : {40, 97, 133, 179, 280}) {
        CAPTURE(tempo);
        Song song = songWith({withSteps("1_steps")});
        song.tempo = Tempo{tempo};
        Song separate = song;
        for (int step = 0; step < 8; ++step) {
            const Note note{.pitch = Pitch{55 + 3 * step}};
            write(separate, {0, step}, note);
            write(song, {0, step}, Note{.pitch = note.pitch, .glide = step > 0});
        }
        Song stopped = withInstrument(song, lively());
        write(stopped, {0, 8}, Stop{});
        const int frames = sampleAt(12 * ticksInStep, tempo, 44100);
        CHECK(firstDifference(playedSong(song, frames), playedSong(stopped, frames)) == -1);

        const Settings shorter = withSteps("0.9_steps");
        CHECK(firstDifference(playedSong(withInstrument(song, shorter), frames),
                  playedSong(withInstrument(separate, shorter), frames))
            == -1);
    }
}

TEST_CASE("a stop, another note or letting go ends a note before its Length does")
{
    Song song = songWith({withSteps("8_steps")});
    write(song, {0, 0}, c2);
    write(song, {0, 3}, Stop{});
    write(song, {0, 5}, c2);
    write(song, {0, 6}, Note{.pitch = Pitch{67}});
    write(song, {0, 9}, Stop{});
    CHECK(firstDifference(playedSong(song, 80000), playedSong(withInstrument(song, lively()), 80000)) == -1);
    CHECK(firstDifference(heldFor(3000, 20000, 44100, withMilliseconds(200)), heldFor(3000, 20000)) == -1);
}

TEST_CASE("a Length that is turned while a note is held counts from the start of the note")
{
    struct Turn {
        Settings from;
        Settings to;
        int held; ///< In samples. The turn comes at sample 11025, after 250 ms or 2 steps.
    };
    const std::string off = "off";
    for (const Turn& turn : {
             Turn{lively(), withMilliseconds(400), 17640},
             Turn{lively(), withMilliseconds(100), 11025}, // Older than that already, so at once.
             Turn{withMilliseconds(300), withMilliseconds(500), 22050},
             Turn{withMilliseconds(500), withMilliseconds(300), 13230},
             Turn{withMilliseconds(300), lively({{"length_ms", off}}), 33075},
             Turn{withSteps("3_steps"), withSteps("4_steps"), 22050},
             Turn{withSteps("4_steps"), withSteps("1_steps"), 11025},
             Turn{lively({{"length_ms", 400.0}, {"length_steps", "3_steps"}}),
                 lively({{"length_ms", 400.0}, {"length_steps", "3_steps"}, {"length_sync", "on"}}), 16538},
             Turn{lively({{"length_ms", 400.0}, {"length_steps", "3_steps"}, {"length_sync", "on"}}),
                 lively({{"length_ms", 400.0}, {"length_steps", "3_steps"}}), 17640},
         }) {
        CAPTURE(turn.held);
        Tape tape(songWith({turn.from}));
        tape.player.sound(0, c2);
        tape.record(11025);
        tape.change(withInstrument(tape.song, turn.to));
        tape.record(33075 - 11025);
        CHECK(firstDifference(tape, heldAndTurned(11025, turn.held, 33075)) == -1);
    }
}

TEST_CASE("a note that fades already keeps fading when its Length is turned")
{
    for (const Settings& later : {withMilliseconds(50), withMilliseconds(1000), withSteps("32_steps"), lively()}) {
        Tape tape(songWith({withMilliseconds(200)}));
        tape.player.sound(0, c2);
        tape.record(9500);
        tape.change(withInstrument(tape.song, later));
        tape.record(10000);
        CHECK(firstDifference(tape, heldAndTurned(9500, 8820, 19500)) == -1);
    }
}

TEST_CASE("a Length that is Off, and every buffer size, change nothing")
{
    const std::string off = "off";
    for (const std::string sync : {"on", "off"}) {
        const Settings settings = lively({{"length_sync", sync}, {"length_ms", off}, {"length_steps", off}});
        // Longer than the longest Length, which is 10 seconds. The low rate makes that quick.
        CHECK(firstDifference(heldFor(88000, 90000, 8000, settings), heldFor(88000, 90000, 8000)) == -1);
    }
    Song song = songWith({withSteps("1.3_steps"), withMilliseconds(77.7)});
    song.tempo = Tempo{133};
    song.shuffle = Shuffle{41};
    for (int step = 0; step < 16; ++step)
        write(song, {step % 3, step},
            Note{.pitch = Pitch{50 + step}, .instrument = InstrumentNumber{1 + step % 2}, .glide = step % 4 == 3});
    const Tape whole = playedSong(song, 90000, 44100, 90000);
    CHECK(loudestIn(whole.left) > 0.1);
    for (const int blockFrames : {1, 37, 441, 4096}) {
        CAPTURE(blockFrames);
        CHECK(firstDifference(playedSong(song, 90000, 44100, blockFrames), whole) == -1);
    }
}
