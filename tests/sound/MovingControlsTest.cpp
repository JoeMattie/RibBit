// How quickly a sound follows a control that is turned while it sounds. The times are those under "No sudden
// jumps" in docs/spec/synth-proposal.md.

#include "tests/sound/Measuring.h"
#include "tests/sound/Tape.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double timeConstant = 0.005;

// The spec gives no limit for these times. It does let the synth work out slow values every 16 samples, which is
// 0.36 ms. In that time, a value that moves with 5 ms goes 7% of its way at most, and a sound that follows it
// steadily is less than half of that beside the exact curve.
constexpr double largestShare = 0.04;

// With 12 semitones up from C-4, a pitch that moves 0.1 ms late is this many cycles behind.
constexpr double mostCycles = 0.1;

Song turned(Song song, const std::string& control, double value)
{
    song.instruments[0].controls[control] = value;
    return song;
}

/// How far a value that moves to its goal has still to go, from 1 to 0.
double wayLeft(double seconds, double constant)
{
    return std::exp(-seconds / constant);
}

/// How many cycles pass within a time, when this is the pitch at each moment.
double cyclesOf(const std::function<double(double)>& hertzAt, double seconds)
{
    constexpr double step = 0.00001;
    double cycles = 0;
    for (double time = step / 2; time < seconds; time += step)
        cycles += hertzAt(time) * step;
    return cycles;
}

struct Move {
    std::string control;
    double from;
    double to;
    bool isInOctaves = false;
};

constexpr int c6 = 108;

/// The level of a sine at C-6, sample by sample, while a control moves after 100 ms.
std::vector<double> levelsDuring(const Move& move, double from, double to)
{
    Song song = songWith({sine({{"decay", 10.0}, {"sustain", 100.0}})});
    if (move.control == "resonance")
        song = turned(song, "cutoff", hertzOfNote(c6));
    if (move.control == "lfo_amount") { // A square that is at its bottom from 80 to 160 ms.
        song.instruments[0].controls["lfo_target"] = "volume";
        song.instruments[0].controls["lfo_shape"] = "square";
        song.instruments[0].controls["lfo_hz"] = 6.25;
    }
    Tape tape(turned(song, move.control, from));
    tape.player.sound(0, Note{.pitch = Pitch{c6}});
    tape.recordSeconds(0.1);
    tape.change(turned(tape.song, move.control, to));
    tape.recordSeconds(0.06);
    return envelopeOf(tape.left, hertzOfNote(c6), tape.sampleRate);
}

} // namespace

TEST_CASE("Volume, Pan, Sustain, Cutoff, Resonance and the LFO's amount move with a time constant of 5 ms")
{
    for (const Move& move : {Move{"volume", 1, 0.25}, Move{"pan", -100, 60}, Move{"sustain", 100, 20},
             Move{"cutoff", 18000, 1000, true}, Move{"resonance", 0, 80}, Move{"lfo_amount", 0, 60}}) {
        CAPTURE(move.control);
        const std::vector<double> levels = levelsDuring(move, move.from, move.to);
        const double loudest = std::ranges::max(levels);
        for (const double milliseconds : {1.5, 5.0, 10.0, 25.0, 50.0}) {
            CAPTURE(milliseconds);
            // The sound must be as loud as with a control that always was where this one is by now.
            const double share = 1 - wayLeft(milliseconds / 1000, timeConstant);
            const double reached = move.isInOctaves ? move.from * std::pow(move.to / move.from, share)
                                                    : move.from + share * (move.to - move.from);
            const auto place = static_cast<std::size_t>(44.1 * (100 + milliseconds));
            CHECK(std::abs(levels[place] - levelsDuring(move, reached, reached)[place]) < largestShare * loudest);
        }
    }
}

TEST_CASE("Tune and To pitch move in semitones with a time constant of 5 ms")
{
    constexpr int c4 = 84;
    constexpr double sweepSeconds = 10;
    constexpr double turnedAfter = 0.2;
    for (const std::string control : {"tune", "sweep_to_pitch"})
        for (const double semitones : {12.0, -12.0, 3.0}) {
            CAPTURE(control);
            CAPTURE(semitones);
            const Song song = songWith({sine({{"sweep_time", 1000 * sweepSeconds}})});
            Tape tape(song);
            tape.player.sound(0, Note{.pitch = Pitch{c4}});
            tape.recordSeconds(turnedAfter);
            const int change = tape.length();
            tape.change(turned(song, control, semitones));
            tape.recordSeconds(0.1);
            const auto hertzAt = [&](double seconds) {
                const double sweep = std::pow(0.001, (turnedAfter + seconds) / sweepSeconds);
                const double goal = semitones * (control == "tune" ? 1 : sweep);
                return hertzOfNote(c4) * std::exp2(goal * (1 - wayLeft(seconds, timeConstant)) / 12);
            };
            const double cycles = cyclesBetween(tape.left, change, change + tape.framesIn(0.05));
            CHECK(std::abs(cycles - cyclesOf(hertzAt, 0.05)) < mostCycles);
        }
}

TEST_CASE("the LFO's jumps on Pitch have a time constant of 1 ms, and those on Volume 5 ms")
{
    constexpr int c4 = 84;
    constexpr double middle = 0.025; // Where a square at 20 Hz falls from its top to its bottom.
    const auto record = [](const std::string& target) {
        Tape tape(songWith({sine(
            {{"lfo_target", target}, {"lfo_shape", "square"}, {"lfo_hz", 20.0}, {"lfo_amount", 100.0}})}));
        tape.player.sound(0, Note{.pitch = Pitch{c4}});
        tape.recordSeconds(0.1);
        return tape;
    };
    const Tape pitch = record("pitch");
    const auto hertzAt = [](double seconds) { return hertzOfNote(c4) * std::exp2(2 * wayLeft(seconds, 0.001) - 1); };
    const double from = middle * pitch.sampleRate;
    const double cycles = cyclesBetween(pitch.left, from, from + 0.02 * pitch.sampleRate);
    CHECK(std::abs(cycles - cyclesOf(hertzAt, 0.02)) < mostCycles);

    const Tape volume = record("volume");
    const std::vector<double> levels = envelopeOf(volume.left, hertzOfNote(c4), volume.sampleRate);
    const double before = levels[static_cast<std::size_t>(volume.framesIn(middle) - 50)];
    for (const double seconds : {0.0025, 0.005, 0.01}) {
        CAPTURE(seconds);
        const double level = levels[static_cast<std::size_t>(volume.framesIn(middle + seconds))] / before;
        CHECK(std::abs(level - wayLeft(seconds, timeConstant)) < largestShare);
    }
}

TEST_CASE("a note that Tune takes above the highest pitch fades out where it was in 5 ms, and comes back in 5 ms")
{
    const Song song = songWith({sine()});
    Tape tape(song);
    tape.player.sound(0, Note{.pitch = Pitch{c6}});
    tape.recordSeconds(0.1);
    const int change = tape.length();
    tape.change(turned(song, "tune", 36));
    tape.recordSeconds(0.1);
    const std::vector<double> levels = envelopeOf(tape.left, hertzOfNote(c6), tape.sampleRate);
    const double before = levels[static_cast<std::size_t>(change - 50)];
    for (const double milliseconds : {1.0, 2.5, 4.0}) {
        CAPTURE(milliseconds);
        const double level = levels[static_cast<std::size_t>(change + tape.framesIn(milliseconds / 1000))] / before;
        CHECK(std::abs(level - (1 - milliseconds / 5)) < 0.05);
    }
    CHECK(decibels(loudestIn(tape.part(change + tape.framesIn(0.01), tape.length()))) < -90);

    const int changeBack = tape.length();
    tape.change(song);
    tape.recordSeconds(0.1);
    const std::vector<double> levelsBack = envelopeOf(tape.left, hertzOfNote(c6), tape.sampleRate);
    for (const double milliseconds : {1.0, 2.5, 4.0, 6.0}) {
        CAPTURE(milliseconds);
        const auto place = static_cast<std::size_t>(changeBack + tape.framesIn(milliseconds / 1000));
        CHECK(std::abs(levelsBack[place] / before - std::min(1.0, milliseconds / 5)) < 0.05);
    }
}
