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
        {"waveform", "sine"}, {"arpeggio", "on"}, {"arpeggio_2", 4.0}, {"arpeggio_3", 7.0}};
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
    controls = {{"waveform", "sine"}, {"arpeggio_2", 12.0}};
    ArpPitches chord;
    chord.set(2, 4);
    chord.set(4, 7);
    std::get<Note>(song.patterns.front().at({0, 0})).arp = chord;
    CHECK(played(song, 12) == played(boxes, 12));
    controls["arpeggio_speed"] = "6_per_step";
    CHECK(played(song, 12) != played(boxes, 12));
}
