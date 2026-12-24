// Changes of sounds that have high tones of their own, so they are compared with what sounds without the change. How,
// and the limits, come from "Measuring clicks" in docs/spec/synth-proposal.md.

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

const std::vector<std::string> waves{"sine", "triangle", "stair_triangle", "saw", "stair_saw", "square", "pulse_25",
    "pulse_12", "pulse_6", "bump", "organ", "chime", "voice", "tear", "metal", "crunch", "hiss", "clap"};
constexpr std::size_t wavesWithPitch = 15; ///< They come first. The others are noise, which leaves no gap.

constexpr int change = 11025; // The recordings change something after 250 ms, or a few samples later.

/// A note whose control goes from one value to another.
std::vector<float> recordTurn(const Turn& turn, const ControlValue& from, const ControlValue& to, int pitch = 60,
    int framesLater = 0, double secondsAfter = 0.3)
{
    Settings settings = turn.others;
    settings[turn.control] = from;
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
            settings[turn.control] = from;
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
    for (const std::string wave : {"sine", "square", "voice"}) {
        CAPTURE(wave);
        CHECK(clickInGap({"waveform", "saw", wave}, 108, 6279, 700) < limit); // C-6
    }
    CHECK(clickInGap({"sub_level", 0.0, 100.0}, 120, 7325, 350) < limit); // C-7
    CHECK(clickInGap({"sub_octave", 1.0, 2.0, {{"sub_level", 100.0}}}, 120, 7325, 350) < limit);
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
struct LoudnessByTune {
    int lowest;
    std::vector<double> loudness;

    LoudnessByTune(const std::string& wave, int pitch, int lowestTune, int highestTune) : lowest(lowestTune)
    {
        for (int eighth = 8 * lowestTune; eighth <= 8 * highestTune; ++eighth) {
            const Turn held{"tune", eighth / 8.0, eighth / 8.0, {{"waveform", wave}}};
            // From 50 to 300 ms, because a low note has too few cycles in 50 ms to show its loudest sample.
            loudness.push_back(loudestAbove8kHz(recordTurn(held, held.from, held.to, pitch, 0, 0.06), 2205, 13230));
        }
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
void checkTune(const std::string& wave, int pitch, const LoudnessByTune& held, int from, int to, int runs = 1,
    double mostAboveThem = limitAsLevel)
{
    CAPTURE(wave);
    CAPTURE(pitch);
    CAPTURE(from);
    CAPTURE(to);
    const Turn turn{"tune", static_cast<double>(from), static_cast<double>(to), {{"waveform", wave}}};
    double loudest = 0;
    for (int run = 0; run < runs; ++run) {
        const std::vector<float> turned = recordTurn(turn, turn.from, turn.to, pitch, 17 * run, 0.06);
        loudest = std::max(loudest, loudestAfterIt(turned, 17 * run));
    }
    CHECK(loudest < held.loudestBetween(from, to) + mostAboveThem);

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
    for (const std::string wave : {"saw", "pulse_6", "metal"}) {
        const LoudnessByTune held(wave, 108, -3, 0);
        checkTune(wave, 108, held, 0, -3);
        checkTune(wave, 108, held, -3, 0);
    }
}

// Two faults that are open. The mark says that the test fails today. Whoever repairs one takes its mark off, and its
// line out of isOpenFault().
TEST_CASE("S4: Tune from 0 to +7 does not click on Pulse 12 at C-3" * doctest::should_fail())
{
    // It gets 0.0051 above the loudest held note, 15 ms after the change. A perfect slide gets 0.0003 above it.
    checkTune("pulse_12", 72, LoudnessByTune("pulse_12", 72, 0, 7), 0, 7, 4);
}

TEST_CASE("S5: Tune from 0 to +12 does not click on Saw at C-3" * doctest::should_fail())
{
    // It gets 0.0033 above the loudest held note, 1 ms after the change, because Oscillator::chooseLayer() lets the old
    // layer go at once in a fast rise. When it fades, that is 0.0012.
    checkTune("saw", 72, LoudnessByTune("saw", 72, 0, 12), 0, 12, 4);
}

namespace {

bool isOpenFault(const std::string& wave, int pitch, int from, int to)
{
    const bool isS4 = wave == "pulse_12" && pitch == 72 && from == 0 && to == 7;
    const bool isS5 = wave == "saw" && pitch + from == 72 && pitch + to == 84;
    return isS4 || isS5;
}

void checkTuneOn(std::size_t firstWave, std::size_t lastWave)
{
    for (std::size_t wave = firstWave; wave <= lastWave; ++wave)
        for (const int pitch : {60, 72, 84, 96, 108}) { // C-2 to C-6.
            // On high notes, the pitch of the two saws passes the 8 kHz edge of the filter. A perfect slide of pure
            // sines then already measures 0.003 to 0.0045 above the held notes. The synth reaches 0.0032.
            const bool passesTheEdge = pitch >= 96 && (waves[wave] == "saw" || waves[wave] == "stair_saw");
            const double most = passesTheEdge ? 0.004 : limitAsLevel;
            const LoudnessByTune held(waves[wave], pitch, -36, 36);
            for (const int semitones : {1, 3, 7, 12, 24, 36})
                for (const int there : {semitones, -semitones})
                    for (const auto& [from, to] : {std::pair(0, there), std::pair(there, 0)})
                        if (!isOpenFault(waves[wave], pitch, from, to))
                            checkTune(waves[wave], pitch, held, from, to, 24, most);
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

TEST_CASE("Tune does not click on any wave: Square to Bump" * doctest::skip())
{
    checkTuneOn(5, 9);
}

TEST_CASE("Tune does not click on any wave: Organ to Metal" * doctest::skip())
{
    checkTuneOn(10, 14);
}
