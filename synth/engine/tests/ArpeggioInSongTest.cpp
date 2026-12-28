#include "synth/engine/SongPlayer.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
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
    CHECK(played(shuffled, 12) == played(straight, 12));
    CHECK(played(straight, 12) != played(withArpOff(straight), 12));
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
    controls = {{"waveform", "sine"}, {"arpeggio_1", 12.0}};
    ArpPitches chord;
    chord.set(1, 0);
    chord.set(2, 4);
    chord.set(4, 7);
    std::get<Note>(song.patterns.front().at({0, 0})).arp = chord;
    CHECK(played(song, 12) == played(boxes, 12));
    controls["arpeggio_speed"] = "6_per_step";
    CHECK(played(song, 12) != played(boxes, 12));
}
