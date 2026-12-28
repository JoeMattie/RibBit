// Changes of sounds that have high tones of their own, so they are compared with what sounds without the change. How,
// and the limits, come from "Measuring clicks" in docs/spec/synth-proposal.md.

#include "synth/instruments/ControlTable.h"
#include "tests/clicks/Turn.h"
#include "tests/sound/Measuring.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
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

/// With their widths, because a width stays when another wave is chosen.
const std::vector<std::string> waves{"sine 50", "triangle 50", "stair_triangle 50", "saw 50", "stair_saw 50", "pulse 50",
    "pulse 25", "pulse 12.5", "pulse 6.25", "bump 50", "organ 50", "chime 50", "voice 50", "tear 50", "metal 50",
    "sine 5", "triangle 20", "stair_triangle 12.5", "saw 5", "stair_saw 30", "bump 10", "organ 20", "chime 5",
    "voice 10", "tear 25", "metal 20", "crunch 50", "crunch 10", "hiss", "clap"};
constexpr std::size_t wavesWithPitch = 26; ///< They come first. The others are noise, which leaves no gap.

/// All that have a width, but Pulse.
const std::vector<std::string> bentWaves{"sine", "triangle", "stair_triangle", "saw", "stair_saw", "bump", "organ",
    "chime", "voice", "tear", "metal", "crunch"};

double rateOf(std::size_t turn)
{
    return turn % 2 == 0 ? 44100 : 48000;
}

/// Noise leaves no gap between its harmonics, so there it is only compared with the widths when held.
bool hasGap(const std::string& wave)
{
    return wave != "crunch";
}

bool isMetal(const std::string& wave)
{
    return wave.starts_with("metal");
}

/// A note with a gap at 6,279 Hz. Metal has half the pitch of its note.
int pitchWithGap(const std::string& wave)
{
    return isMetal(wave) ? 120 : 108; // C-7 or C-6.
}

constexpr int change = 11025; // The recordings change something after 250 ms, or a few samples later.

/// A note whose control goes from one value to another.
std::vector<float> recordTurn(const Turn& turn, const ControlValue& from, const ControlValue& to, int pitch = 60,
    int framesLater = 0, double secondsAfter = 0.3)
{
    Settings settings = turn.others;
    put(settings, turn.control, from);
    Tape tape(songWith({settings}), turn.sampleRate);
    tape.player.sound(0, {.pitch = Pitch{pitch}});
    tape.record(change + framesLater);
    setControl(turn.control, to)(tape);
    tape.recordSeconds(secondsAfter);
    CHECK(std::ranges::equal(tape.left, tape.right)); // The sound is in the middle, so one side is enough.
    return tape.left;
}

double loudestAbove8kHz(const std::vector<float>& sound, int from, int until, double sampleRate = 44100)
{
    const std::vector<double> rest = above8kHz(sound, sampleRate);
    double loudest = 0;
    for (int frame = from; frame < until; ++frame)
        loudest = std::max(loudest, std::abs(rest[static_cast<std::size_t>(frame)]));
    return loudest;
}

/// In the 50 ms after the change.
double loudestAfterIt(const std::vector<float>& sound, int framesLater = 0, double sampleRate = 44100)
{
    const int from = change + framesLater;
    return loudestAbove8kHz(sound, from, from + static_cast<int>(sampleRate / 20), sampleRate);
}

/// For sounds that have something above 8 kHz of their own. They are compared with the old setting all the
/// way and with the new one all the way.
void checkAgainstBothSettings(const Turn& turn)
{
    const int settled = change + static_cast<int>(turn.sampleRate / 10); // 100 ms later.
    const auto loudest = [&](const std::vector<float>& sound) { return loudestAfterIt(sound, 0, turn.sampleRate); };
    const std::vector<float> before = recordTurn(turn, turn.from, turn.from);
    const std::vector<float> after = recordTurn(turn, turn.to, turn.to);
    const std::vector<float> turned = recordTurn(turn, turn.from, turn.to);
    CHECK(std::equal(turned.begin(), turned.begin() + change, before.begin()));

    CHECK(loudest(turned) < std::max(loudest(before), loudest(after)) + limitAsLevel);

    double difference = 0;
    for (auto frame = static_cast<std::size_t>(settled); frame < turned.size(); ++frame)
        difference = std::max(difference, std::abs(double{turned[frame]} - after[frame]));
    CHECK(difference < 0.0000316); // -90 dBFS.
}

} // namespace

TEST_CASE("another Wave, Type or Sub comes in without a click, and then sounds as if it had always been there")
{
    std::vector<Turn> turns;
    for (std::size_t index = 0; index < waves.size(); ++index) // The test of all 870 changes runs by hand.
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
            Tape tape(songWith({settings}), turn.sampleRate);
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

/// A held note whose Width is dragged from the change on. `stepsLater` moves the steps to other places in the wave.
std::vector<float> recordDrag(
    const std::string& wave, const std::vector<double>& widths, int pitch, int framesLater, double sampleRate)
{
    Tape tape(songWith({withWave(wave, {{"width", widths.back()}})}), sampleRate);
    tape.player.sound(0, {.pitch = Pitch{pitch}});
    tape.record(change + framesLater);
    for (const double width : widths) {
        setControl("width", width)(tape);
        tape.record(tape.framesIn(0.01) + framesLater % 5);
    }
    tape.recordSeconds(0.1);
    return tape.left;
}

using Widths = std::pair<double, double>;

constexpr std::array jumps{Widths{50, 25}, Widths{50, 6.25}, Widths{50, 5}, Widths{50, 49}, Widths{37, 12.5},
    Widths{30, 31}, Widths{5, 41.7}};
constexpr std::array drags{Widths{50, 5}, Widths{50, 30}, Widths{14, 5}};

void checkJump(const std::string& wave, const Widths& widths, double sampleRate)
{
    for (const auto& [from, to] : {widths, Widths{widths.second, widths.first}}) {
        CAPTURE(wave);
        CAPTURE(from);
        CAPTURE(to);
        CAPTURE(sampleRate);
        const Turn turn{"width", from, to, withWave(wave), sampleRate};
        checkAgainstBothSettings(turn);
        if (!hasGap(wave))
            continue;
        CHECK(clickInGap(turn, pitchWithGap(wave), 6279, 700) < limit);
        if (!isMetal(wave))
            CHECK(clickInGap(turn, 120, 12558, 700) < limit); // C-7
    }
}

void checkDrag(const std::string& wave, const Widths& range, double sampleRate, int runs)
{
    CAPTURE(wave);
    CAPTURE(range.first);
    CAPTURE(range.second);
    CAPTURE(sampleRate);
    const std::vector<double> widths = widthsOfDrag(range.first, range.second);
    const int until = change + static_cast<int>(static_cast<double>(widths.size()) * sampleRate / 100);
    double held = 0;
    for (const double width : widths) {
        const Turn turn{"width", width, width, withWave(wave), sampleRate};
        held = std::max(held, loudestAbove8kHz(recordTurn(turn, turn.from, turn.to), change, until, sampleRate));
    }
    for (int run = 0; run < runs; ++run) {
        CAPTURE(run);
        const std::vector<float> low = recordDrag(wave, widths, 60, 17 * run, sampleRate);
        CHECK(loudestAbove8kHz(low, change, until, sampleRate) < held + limitAsLevel);
        if (!hasGap(wave))
            continue;
        const std::vector<float> high = recordDrag(wave, widths, pitchWithGap(wave), 17 * run, sampleRate);
        const std::vector<double> gap = levelsNear(high, 6279, 700, sampleRate);
        CHECK(decibels(*std::max_element(gap.begin() + change - 221, gap.begin() + until)) < limit);
    }
}

} // namespace

TEST_CASE("a jump of Width does not click, and then the wave sounds as if it had always been that wide")
{
    for (const Widths& widths : jumps)
        checkJump("pulse", widths, 44100);
    for (std::size_t wave = 0; wave < bentWaves.size(); ++wave) // The test of all jumps runs by hand.
        checkJump(bentWaves[wave], jumps[(wave + 2) % jumps.size()], rateOf(wave));
}

TEST_CASE("Width does not click while a hand drags it")
{
    for (const Widths& range : drags)
        checkDrag("pulse", range, 44100, 8);
    for (std::size_t wave = 0; wave < bentWaves.size(); ++wave)
        checkDrag(bentWaves[wave], drags[wave % drags.size()], rateOf(wave + 1), 1);
}

TEST_CASE("a wave that somebody draws again while it sounds comes in without a click")
{
    const DrawnWave hills{"Hills", {0, 9'000, 2'000, 7'000, 0, -4'000, 0}};
    const DrawnWave jump{"Jump", {-10'000, -2'000, 10'000}};
    const DrawnWave spikes{"Spikes", {0, 10'000, 0, 0, -10'000, 0, 0, 7'000, 0, 0, 0}};
    for (const auto& [from, to] : {std::pair(hills, jump), std::pair(jump, spikes), std::pair(spikes, hills)})
        for (const double width : {50.0, 20.0}) {
            CAPTURE(from.name);
            CAPTURE(width);
            const Turn turn{"drawn_wave", from, to, {{"waveform", "drawn"}, {"width", width}}};
            checkAgainstBothSettings(turn);
            CHECK(clickInGap(turn, 108, 6279, 700) < limit);
        }
    const Settings drawn{{"drawn_wave", jump}};
    for (const std::string other : {"sine", "saw", "hiss"}) {
        checkAgainstBothSettings({"waveform", other, "drawn", drawn});
        checkAgainstBothSettings({"waveform", "drawn", other, drawn});
    }
}

namespace {

void checkWidthsOn(std::size_t firstWave, std::size_t lastWave)
{
    for (std::size_t wave = firstWave; wave <= lastWave; ++wave)
        for (const double sampleRate : {44100.0, 48000.0}) {
            for (const Widths& widths : jumps)
                checkJump(bentWaves[wave], widths, sampleRate);
            for (const Widths& range : drags)
                checkDrag(bentWaves[wave], range, sampleRate, 8);
        }
}

} // namespace

// Run them by hand after a change to the waves or to how a width fades, in a release build:
// clicks_tests --no-skip -tc="Width does not click on any*"
TEST_CASE("Width does not click on any wave: Sine to Stair Saw" * doctest::skip())
{
    checkWidthsOn(0, 4);
}

TEST_CASE("Width does not click on any wave: Bump to Crunch" * doctest::skip())
{
    checkWidthsOn(5, 11);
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
            const int pitch = std::max(pitchWithGap(waves[from]), pitchWithGap(waves[to]));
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

TEST_CASE("Tune does not click on narrow waves that are loud up to their last harmonic, when it goes up by an octave")
{
    // With the usual room to rise, these were 0.0286, 0.0136 and 0.0052 above the loudest held note.
    checkTune("metal 12.5", 96, LoudnessByTune("metal 12.5", 96, -12, 1), -12, 0, 24);
    checkTune("chime 25", 108, LoudnessByTune("chime 25", 108, 0, 12), 0, 12, 24);
    checkTune("tear 25", 108, LoudnessByTune("tear 25", 108, 0, 12), 0, 12, 24);
}

namespace {

void checkTuneOn(const std::string& wave)
{
    for (const int pitch : {60, 72, 84, 96, 108}) { // C-2 to C-6.
        const LoudnessByTune held(wave, pitch, -36, 36);
        for (const int semitones : {1, 3, 7, 12, 24, 36})
            for (const int there : {semitones, -semitones})
                for (const auto& [from, to] : {std::pair(0, there), std::pair(there, 0)})
                    checkTune(wave, pitch, held, from, to, 24);
    }
}

void checkTuneOn(std::size_t firstWave, std::size_t lastWave)
{
    for (std::size_t wave = firstWave; wave <= lastWave; ++wave)
        checkTuneOn(waves[wave]);
}

void checkTuneOnBentWaves(const std::string& width)
{
    for (const std::string& wave : bentWaves)
        if (hasGap(wave))
            checkTuneOn(wave + " " + width);
}

} // namespace

// Run them by hand after a change to the waves or to how the pitch moves, in a release build:
// clicks_tests --no-skip -tc="Tune does not click on any*"
// That takes some minutes. They are seven so that they can run side by side.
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

TEST_CASE("Tune does not click on any wave: at 5%" * doctest::skip())
{
    checkTuneOnBentWaves("5");
}

TEST_CASE("Tune does not click on any wave: at 12.5%" * doctest::skip())
{
    checkTuneOnBentWaves("12.5");
}

TEST_CASE("Tune does not click on any wave: at 25%" * doctest::skip())
{
    checkTuneOnBentWaves("25");
}

TEST_CASE("Tune does not click on any wave: at 41.7%" * doctest::skip())
{
    checkTuneOnBentWaves("41.7");
}
