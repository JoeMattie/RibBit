// Changes of sounds that have high tones of their own, so they are compared with what sounds without the change. How,
// and the limits, come from "Measuring clicks" in docs/spec/synth-proposal.md.

#include "synth/instruments/ControlTable.h"
#include "tests/clicks/Turn.h"
#include "tests/sound/Measuring.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <numbers>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double limit = -50;
constexpr double limitAsLevel = 0.003; // The same limit, as the spec gives it for these comparisons.

const std::vector<std::string> waves{"sine", "triangle", "stair_triangle", "saw", "stair_saw", "pulse 50", "pulse 25",
    "pulse 12.5", "pulse 6.25", "bump", "organ", "chime", "voice", "tear", "metal", "crunch", "hiss", "clap"};
constexpr std::size_t wavesWithPitch = 15; ///< They come first. The others are noise, which leaves no gap.

constexpr int change = 11025; // The recordings change something after 250 ms, or a few samples later.

/// A note whose control goes from one value to another.
std::vector<float> recordTurn(const Turn& turn, const ControlValue& from, const ControlValue& to, int pitch = 60,
    int framesLater = 0, double secondsAfter = 0.3)
{
    Settings settings = turn.others;
    put(settings, turn.control, from);
    Tape tape(songWith({settings}));
    tape.player.sound(0, {.pitch = Pitch{pitch}});
    tape.record(change + framesLater);
    setControl(turn.control, to)(tape);
    tape.recordSeconds(secondsAfter);
    CHECK(std::ranges::equal(tape.left, tape.right)); // The sound is in the middle, so one side is enough.
    return tape.left;
}

double loudestAbove8kHz(const std::vector<float>& sound, int from, int until)
{
    const std::vector<double> rest = above8kHz(sound, 44100);
    double loudest = 0;
    for (int frame = from; frame < until; ++frame)
        loudest = std::max(loudest, std::abs(rest[static_cast<std::size_t>(frame)]));
    return loudest;
}

/// In the 50 ms after the change.
double loudestAfterIt(const std::vector<float>& sound, int framesLater = 0)
{
    return loudestAbove8kHz(sound, change + framesLater, change + framesLater + 2205);
}

/// For sounds that have something above 8 kHz of their own. They are compared with the old setting all the
/// way and with the new one all the way.
void checkAgainstBothSettings(const Turn& turn)
{
    constexpr int settled = change + 4410; // 100 ms later.
    const std::vector<float> before = recordTurn(turn, turn.from, turn.from);
    const std::vector<float> after = recordTurn(turn, turn.to, turn.to);
    const std::vector<float> turned = recordTurn(turn, turn.from, turn.to);
    CHECK(std::equal(turned.begin(), turned.begin() + change, before.begin()));

    CHECK(loudestAfterIt(turned) < std::max(loudestAfterIt(before), loudestAfterIt(after)) + limitAsLevel);

    double difference = 0;
    for (std::size_t frame = settled; frame < turned.size(); ++frame)
        difference = std::max(difference, std::abs(double{turned[frame]} - after[frame]));
    CHECK(difference < 0.0000316); // -90 dBFS.
}

} // namespace

TEST_CASE("another Wave, Type or Sub comes in without a click, and then sounds as if it had always been there")
{
    std::vector<Turn> turns;
    for (std::size_t index = 0; index < waves.size(); ++index) // The test of all 306 changes runs by hand.
        turns.push_back({"waveform", waves[index], waves[(index + 5) % waves.size()]});
    for (const std::string wave : {"saw", "hiss"})
        for (const std::string type : {"band", "high"}) {
            turns.push_back({"filter_type", "low", type, {{"waveform", wave}, {"cutoff", 2000.0}}});
            turns.push_back({"filter_type", type, "low", {{"waveform", wave}, {"cutoff", 2000.0}}});
        }
    for (const std::string wave : {"sine", "saw"}) {
        turns.push_back({"sub_level", 0.0, 100.0, {{"waveform", wave}}});
        turns.push_back({"sub_level", 100.0, 0.0, {{"waveform", wave}}});
        turns.push_back({"sub_octave", 1.0, 2.0, {{"waveform", wave}, {"sub_level", 100.0}}});
        turns.push_back({"sub_octave", 2.0, 1.0, {{"waveform", wave}, {"sub_level", 100.0}}});
    }
    for (const Turn& turn : turns) {
        CAPTURE(turn.control);
        CAPTURE(std::get<std::string>(turn.others.contains("waveform") ? turn.others.at("waveform") : turn.from));
        checkAgainstBothSettings(turn);
    }
}

namespace {

/// The loudest sound in a gap between the harmonics while a control goes there and back, in dBFS. Any sound there
/// is a click.
double clickInGap(const Turn& turn, int pitch, double hertz, double width, int runs = 4)
{
    double loudest = 0;
    for (const auto& [from, to] : {std::pair(turn.from, turn.to), std::pair(turn.to, turn.from)})
        for (int run = 0; run < runs; ++run) {
            Settings settings = turn.others;
            put(settings, turn.control, from);
            Tape tape(songWith({settings}));
            tape.player.sound(0, {.pitch = Pitch{pitch}});
            tape.record(tape.framesIn(0.1) + 17 * run);
            const int turnedAt = tape.length();
            setControl(turn.control, to)(tape);
            tape.recordSeconds(0.1);
            CHECK(std::ranges::equal(tape.left, tape.right)); // The sound is in the middle, so one side is enough.
            const std::vector<double> levels = levelsNear(tape.left, hertz, width, tape.sampleRate);
            const auto start = levels.begin() + turnedAt;
            loudest = std::max(loudest, *std::max_element(start - tape.framesIn(0.005), start + tape.framesIn(0.05)));
        }
    return decibels(loudest);
}

} // namespace

TEST_CASE("another Wave or Sub does not click on high notes either")
{
    for (const std::string wave : {"sine", "pulse 50", "voice"}) {
        CAPTURE(wave);
        CHECK(clickInGap({"waveform", "saw", wave}, 108, 6279, 700) < limit); // C-6
    }
    CHECK(clickInGap({"sub_level", 0.0, 100.0}, 120, 7325, 350) < limit); // C-7
    CHECK(clickInGap({"sub_octave", 1.0, 2.0, {{"sub_level", 100.0}}}, 120, 7325, 350) < limit);
}

namespace {

/// The widths of a slider that a hand pulls down and up again, one every 10 ms.
std::vector<double> widthsOfDrag(double from, double to)
{
    std::vector<double> widths;
    const ControlInfo& info = controlInfo(Control::width);
    for (const auto& [start, end] : {std::pair(from, to), std::pair(to, from)})
        for (int step = 1; step <= 12; ++step)
            widths.push_back(valueAt(info, std::lerp(positionOf(info, start), positionOf(info, end), step / 12.0)));
    return widths;
}

/// A held pulse whose Width is dragged from the change on. `stepsLater` moves the steps to other places in the wave.
std::vector<float> recordDrag(const std::vector<double>& widths, int pitch, int framesLater)
{
    Tape tape(songWith({withWave("pulse", {{"width", widths.back()}})}));
    tape.player.sound(0, {.pitch = Pitch{pitch}});
    tape.record(change + framesLater);
    for (const double width : widths) {
        setControl("width", width)(tape);
        tape.record(441 + framesLater % 5);
    }
    tape.recordSeconds(0.1);
    return tape.left;
}

} // namespace

TEST_CASE("a jump of Width does not click, and then the pulse sounds as if it had always been that wide")
{
    for (const auto& [from, to] : {std::pair(50.0, 25.0), std::pair(50.0, 6.25), std::pair(50.0, 5.0),
             std::pair(50.0, 49.0), std::pair(37.0, 12.5), std::pair(30.0, 31.0), std::pair(5.0, 41.7)})
        for (const auto& [start, end] : {std::pair(from, to), std::pair(to, from)}) {
            CAPTURE(start);
            CAPTURE(end);
            const Turn turn{"width", start, end, withWave("pulse")};
            checkAgainstBothSettings(turn);
            CHECK(clickInGap(turn, 108, 6279, 700) < limit); // C-6
            CHECK(clickInGap(turn, 120, 12558, 700) < limit); // C-7
        }
}

TEST_CASE("Width does not click while a hand drags it")
{
    for (const auto& [from, to] : {std::pair(50.0, 5.0), std::pair(50.0, 30.0), std::pair(14.0, 5.0)}) {
        CAPTURE(from);
        CAPTURE(to);
        const std::vector<double> widths = widthsOfDrag(from, to);
        const int until = change + static_cast<int>(widths.size()) * 441;
        double held = 0;
        for (const double width : widths) {
            const Turn turn{"width", width, width, withWave("pulse")};
            held = std::max(held, loudestAbove8kHz(recordTurn(turn, turn.from, turn.to), change, until));
        }
        for (int run = 0; run < 8; ++run) {
            CAPTURE(run);
            const std::vector<float> low = recordDrag(widths, 60, 17 * run);
            CHECK(loudestAbove8kHz(low, change, until) < held + limitAsLevel);
            const std::vector<float> high = recordDrag(widths, 108, 17 * run);
            const std::vector<double> gap = levelsNear(high, 6279, 700, 44100);
            CHECK(decibels(*std::max_element(gap.begin() + change - 221, gap.begin() + until)) < limit);
        }
    }
}

// All changes that the spec names. Run it by hand after a change to the waves, in a release build:
// clicks_tests --no-skip -tc="no change*"
TEST_CASE("no change from one wave to another clicks, among all of them" * doctest::skip())
{
    for (std::size_t from = 0; from < waves.size(); ++from)
        for (std::size_t to = 0; to < waves.size(); ++to) {
            if (from == to)
                continue;
            CAPTURE(waves[from]);
            CAPTURE(waves[to]);
            checkAgainstBothSettings({"waveform", waves[from], waves[to]});
            if (from > to || from >= wavesWithPitch || to >= wavesWithPitch)
                continue; // In the gap, the way back is tried together with the way there.
            const bool hasMetal = waves[from] == "metal" || waves[to] == "metal"; // It has half the pitch of the note.
            const int pitch = hasMetal ? 120 : 108;
            CHECK(clickInGap({"waveform", waves[from], waves[to]}, pitch, 6279, 700, 24) < limit);
        }
}

namespace {

/// How loud a wave is above 8 kHz at every Tune from the lowest to the highest, in steps of an eighth of a semitone.
/// Tune moves in whole semitones, so the steps in between are set with Fine.
struct LoudnessByTune {
    int lowest;
    std::vector<double> loudness;

    LoudnessByTune(const std::string& wave, int pitch, int lowestTune, int highestTune) : lowest(lowestTune)
    {
        for (int eighth = 8 * lowestTune; eighth <= 8 * highestTune; ++eighth) {
            const double semitones = eighth / 8.0;
            const int tune = static_cast<int>(std::floor(semitones));
            const int fine = static_cast<int>(std::lround((semitones - tune) * 100));
            const Turn held{"tune", double(tune), double(tune), withWave(wave, {{"fine_tune", double(fine)}})};
            // From 50 to 300 ms, because a low note has too few cycles in 50 ms to show its loudest sample.
            loudness.push_back(loudestAbove8kHz(recordTurn(held, held.from, held.to, pitch, 0, 0.06), 2205, 13230));
        }
        const std::size_t zero = static_cast<std::size_t>(8 * (0 - lowest));
        CHECK(loudness.size() > zero + 4);
        CHECK(loudness.at(zero) != loudness.at(zero + 4)); // Half a semitone is not the same as none.
    }

    double loudestBetween(int one, int other) const
    {
        const auto from = loudness.begin() + 8 * (std::min(one, other) - lowest);
        return *std::max_element(from, from + 8 * std::abs(one - other) + 1);
    }
};

/// The level from 100 ms after the change on. It is faded in and out, because a low note has only a few cycles there,
/// and one that is cut in two would count too much.
double levelAfterwards(const std::vector<float>& sound)
{
    const std::span<const float> part = std::span(sound).subspan(change + 4410);
    double sum = 0;
    for (std::size_t frame = 0; frame < part.size(); ++frame) {
        const double place = static_cast<double>(frame) / static_cast<double>(part.size());
        sum += std::pow(part[frame] * std::sin(std::numbers::pi * place), 2);
    }
    return std::sqrt(sum / static_cast<double>(part.size()));
}

/// On its way, the pitch passes notes that can be brighter than both ends. So it is compared with all of them. Each
/// run makes the change 17 samples later, so at another place in the wave.
void checkTune(const std::string& wave, int pitch, const LoudnessByTune& held, int from, int to, int runs = 1)
{
    CAPTURE(wave);
    CAPTURE(pitch);
    CAPTURE(from);
    CAPTURE(to);
    const Turn turn{"tune", static_cast<double>(from), static_cast<double>(to), withWave(wave)};
    double loudest = 0;
    for (int run = 0; run < runs; ++run) {
        const std::vector<float> turned = recordTurn(turn, turn.from, turn.to, pitch, 17 * run, 0.06);
        loudest = std::max(loudest, loudestAfterIt(turned, 17 * run));
    }
    CHECK(loudest < held.loudestBetween(from, to) + limitAsLevel);

    const double level = levelAfterwards(recordTurn(turn, turn.from, turn.to, pitch));
    const double wanted = levelAfterwards(recordTurn(turn, turn.to, turn.to, pitch));
    if (wanted == 0) // Above the highest pitch.
        CHECK(level == 0);
    else
        CHECK(std::abs(decibels(level / wanted)) < 0.1);
}

} // namespace

TEST_CASE("Tune does not click on bright waves either, and then has the loudness of the new note")
{
    for (const std::string wave : {"saw", "pulse 6.25", "metal"}) {
        const LoudnessByTune held(wave, 108, -3, 1);
        checkTune(wave, 108, held, 0, -3);
        checkTune(wave, 108, held, -3, 0);
    }
}

TEST_CASE("Tune from 0 to +7 does not click on a pulse of 12.5% at C-3")
{
    // Measured 0.000398 below the loudest held note, at 4 places in the wave.
    checkTune("pulse 12.5", 72, LoudnessByTune("pulse 12.5", 72, 0, 7), 0, 7, 4);
}

TEST_CASE("Tune from 0 to +12 does not click on Saw at C-3")
{
    // Measured 0.001908 above the loudest held note, at 4 places in the wave.
    checkTune("saw", 72, LoudnessByTune("saw", 72, 0, 12), 0, 12, 4);
}

TEST_CASE("Tune from +36 to 0 does not click on Stair Saw at C-5")
{
    // 11 runs reach the place in the wave where a jump of Tune shows.
    checkTune("stair_saw", 96, LoudnessByTune("stair_saw", 96, 0, 36), 36, 0, 11);
}

namespace {

void checkTuneOn(std::size_t firstWave, std::size_t lastWave)
{
    for (std::size_t wave = firstWave; wave <= lastWave; ++wave)
        for (const int pitch : {60, 72, 84, 96, 108}) { // C-2 to C-6.
            const LoudnessByTune held(waves[wave], pitch, -36, 36);
            for (const int semitones : {1, 3, 7, 12, 24, 36})
                for (const int there : {semitones, -semitones})
                    for (const auto& [from, to] : {std::pair(0, there), std::pair(there, 0)})
                        checkTune(waves[wave], pitch, held, from, to, 24);
        }
}

} // namespace

// Run them by hand after a change to the waves or to how the pitch moves, in a release build:
// clicks_tests --no-skip -tc="Tune does not click on any*"
// That takes some minutes. They are three so that they can run side by side.
TEST_CASE("Tune does not click on any wave: Sine to Stair Saw" * doctest::skip())
{
    checkTuneOn(0, 4);
}

TEST_CASE("Tune does not click on any wave: Pulse to Bump" * doctest::skip())
{
    checkTuneOn(5, 9);
}

TEST_CASE("Tune does not click on any wave: Organ to Metal" * doctest::skip())
{
    checkTuneOn(10, 14);
}
