#include "synth/engine/SongPlayer.h"
#include "synth/voices/tests/Measure.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int framesInStep = 6000; // At 120 beats a minute and 48,000 samples a second.

/// One note on the first step, which is held for all of the song. The arpeggiator has three pitches, so it is in the
/// middle of a round when the pattern ends.
Song heldNote()
{
    Song song = songWithFourPatterns();
    song.instruments.front().controls = {
        {"waveform", "sine"}, {"release", 10.0}, {"arpeggio", "on"}, {"arpeggio_2", 4.0}, {"arpeggio_3", 7.0}};
    song.patterns.front().at({0, 0}) = Note{};
    return song;
}

Song withArpOff(Song song)
{
    song.instruments.front().controls["arpeggio"] = "off";
    return song;
}

Song atSpeed(Song song, const char* speed)
{
    song.instruments.front().controls["arpeggio_speed"] = speed;
    return song;
}

std::vector<float> rendered(SongPlayer& player, const Song& song, int steps)
{
    const PlayableSong playable(std::make_shared<const Song>(song));
    std::vector<float> left(static_cast<std::size_t>(steps * framesInStep));
    std::vector<float> right(left.size());
    player.render(playable, {left, right});
    return left;
}

std::vector<float> played(const Song& song, int steps)
{
    const auto player = std::make_unique<SongPlayer>(48000);
    player->play({0, 0});
    return rendered(*player, song, steps);
}

} // namespace

TEST_CASE("Shuffle moves notes and not the run of the arpeggiator, which counts steps of the same length")
{
    const Song straight = heldNote();
    Song shuffled = straight;
    shuffled.shuffle = Shuffle{70};
    for (const char* speed : {"4_per_step", "1_per_step", "1_per_3_steps", "2_per_3_steps", "5_per_4_steps"}) {
        CAPTURE(speed);
        CHECK(played(atSpeed(shuffled, speed), 12) == played(atSpeed(straight, speed), 12));
        CHECK(played(atSpeed(straight, speed), 12) != played(withArpOff(straight), 12));
    }
}

TEST_CASE("the five pitches of an arp note change on time at every kind of speed, and the run then begins again")
{
    struct Run {
        const char* speed;
        double steps; // For all five pitches.
    };
    constexpr std::array<int, 5> pitches{0, 12, 5, -7, 9};
    constexpr Pitch key{96}; // High, so that a short piece is enough to tell them apart.
    Song song = heldNote();
    ArpPitches chord;
    for (std::size_t place = 0; place < pitches.size(); ++place)
        chord.set(place, pitches[place]);
    song.patterns.front().at({0, 0}) = Note{.pitch = key, .arp = chord};
    const auto delay = static_cast<std::size_t>(std::make_unique<SongPlayer>(48000)->delayFrames());
    for (const auto& [speed, steps] : {Run{"1_per_4_steps", 20}, {"3_per_8_steps", 40.0 / 3}, {"2_per_3_steps", 7.5},
                                       {"5_per_4_steps", 4}, {"4_per_3_steps", 3.75}, {"3_per_2_steps", 10.0 / 3},
                                       {"5_per_2_steps", 2}, {"5_per_step", 1}}) {
        CAPTURE(speed);
        const std::vector<float> sound = played(atSpeed(song, speed), static_cast<int>(steps * 1.4) + 2);
        const auto loudestAt = [&](double step) { // In the 8 ms after it.
            const auto part = std::span(sound).subspan(delay + static_cast<std::size_t>(step * framesInStep), 384);
            return *std::ranges::max_element(pitches, {}, [&](int semitones) {
                return measure::levelAt(part, measure::hertzOf(key) * std::exp2(semitones / 12.0), 48000);
            });
        };
        for (std::size_t turn = 0; turn < 7; ++turn) {
            CAPTURE(turn);
            const int wanted = pitches[turn % pitches.size()];
            const double from = static_cast<double>(turn) * steps / 5;
            CHECK(loudestAt(from + 0.01) == wanted);
            CHECK(loudestAt(from + steps / 5 - 0.074) == wanted); // It ends 0.01 steps before the next one.
        }
    }
}

TEST_CASE("a held note runs on over the end of a pattern, and does not begin with the first pitch there")
{
    Song song = heldNote();
    song.order.push_back(Column::with(patternWithNumber(1))); // Without notes.
    const auto byHand = std::make_unique<SongPlayer>(48000);
    byHand->sound(0, Note{});
    const std::vector<float> heard = played(song, stepCount + 6);
    CHECK(heard == rendered(*byHand, song, stepCount + 6));
    CHECK(heard != played(withArpOff(song), stepCount + 6));
}

TEST_CASE("an arp note plays its chord in a song whose instrument has Arp off, and at the speed that is set there")
{
    const Song boxes = heldNote();
    Song song = boxes;
    ControlValues& controls = song.instruments.front().controls;
    controls = {{"waveform", "sine"}, {"release", 10.0}, {"arpeggio_2", 12.0}};
    ArpPitches chord;
    chord.set(2, 4);
    chord.set(4, 7);
    std::get<Note>(song.patterns.front().at({0, 0})).arp = chord;
    CHECK(played(song, 12) == played(boxes, 12));
    controls["arpeggio_speed"] = "6_per_step";
    CHECK(played(song, 12) != played(boxes, 12));
}

TEST_CASE("an automation note changes the envelope and Length of a run from the next pitch on, and the rest at once")
{
    constexpr int steps = 14;
    constexpr std::size_t change = 6 * framesInStep; // Within the second pitch.
    constexpr std::size_t nextPitch = 8 * framesInStep;
    constexpr std::size_t lastPitch = 12 * framesInStep; // Where the third one is let go.
    Song song = atSpeed(heldNote(), "1_per_4_steps");
    ControlValues& controls = song.instruments.front().controls;
    for (const auto& [control, value] : std::vector<std::pair<std::string, double>>{
             {"decay", 300.0}, {"sustain", 50.0}, {"release", 100.0}, {"volume", 0.5}}) // Too low for the limiter.
        controls[control] = value;
    const std::vector<float> before = played(song, steps);
    const auto delay = static_cast<std::size_t>(std::make_unique<SongPlayer>(48000)->delayFrames());
    const auto heardFrom = [&](const std::string& control, double value) {
        Song changed = song;
        changed.patterns.front().automation[{0, 6}].changes = {{"instrument.1." + control, value}};
        const std::vector<float> after = played(changed, steps);
        return static_cast<std::size_t>(std::ranges::mismatch(after, before).in1 - after.begin()) - delay;
    };
    for (const auto& [control, value] : std::vector<std::pair<std::string, double>>{
             {"attack", 20.0}, {"decay", 50.0}, {"sustain", 30.0}, {"length_ms", 60.0}, {"release", 900.0}}) {
        CAPTURE(control);
        const std::size_t from = heardFrom(control, value);
        CHECK(from >= nextPitch);
        CHECK(from < (control == "release" ? lastPitch : nextPitch) + framesInStep);
    }
    for (const auto& [control, value] :
        std::vector<std::pair<std::string, double>>{{"volume", 0.2}, {"tune", 3.0}, {"cutoff", 300.0}}) {
        CAPTURE(control);
        const std::size_t from = heardFrom(control, value);
        CHECK(from >= change);
        CHECK(from < change + 100);
    }
}

TEST_CASE("a run is not over in the gaps between its pitches, and a stop or the end of the song ends it at once")
{
    Song song = atSpeed(heldNote(), "1_per_4_steps");
    song.instruments.front().controls["length_ms"] = 20.0;
    const PlayableSong playable(std::make_shared<const Song>(song));
    const auto loudestOf = [&](SongPlayer& player, int frames) {
        std::vector<float> left(static_cast<std::size_t>(frames)), right(left.size());
        player.render(playable, {left, right});
        return std::abs(*std::ranges::max_element(left, {}, [](float sample) { return std::abs(sample); }));
    };
    const auto player = std::make_unique<SongPlayer>(48000);
    player->play({0, 0});
    loudestOf(*player, 6 * framesInStep);
    CHECK(loudestOf(*player, framesInStep) == 0);
    CHECK_FALSE(player->isSilent());
    CHECK(loudestOf(*player, 2 * framesInStep) > 0.1f);
    loudestOf(*player, 2 * framesInStep);
    player->stop();
    loudestOf(*player, framesInStep);
    CHECK(player->isSilent());
    CHECK(loudestOf(*player, 9 * framesInStep) == 0);

    song.patterns.front().at({0, 9}) = Stop{};
    const std::vector<float> stopped = played(song, 20);
    CHECK(std::ranges::all_of(std::span(stopped).subspan(10 * framesInStep), [](float sample) { return sample == 0; }));
}
