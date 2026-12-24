// Notes from the keyboard, played over a song.

#include "synth/engine/SongPlayer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <vector>

using namespace iconsequence;

namespace {

/// Plays a song one step of 6000 frames at a time.
struct Player {
    explicit Player(const Song& songToPlay) : song(std::make_shared<const Song>(songToPlay)) {}

    float loudestOfNextStep()
    {
        player.render(song, {left, right});
        return std::ranges::max(left);
    }

    PlayableSong song;
    SongPlayer player{48000};
    std::vector<float> left = std::vector<float>(6000);
    std::vector<float> right = std::vector<float>(6000);
};

} // namespace

TEST_CASE("a key sounds from the moment it goes down until it is let go, also while the song plays")
{
    const Song song = makeNewSong();
    Player keys(song);
    keys.player.play(startOfSong(song));
    CHECK(keys.loudestOfNextStep() == 0.0f);
    keys.player.sound(0, Note{});
    for (int step = 0; step < 20; ++step)
        CHECK(keys.loudestOfNextStep() > 0.01f);
    keys.player.letGo(0);
    keys.loudestOfNextStep(); // The fade-out.
    CHECK(keys.loudestOfNextStep() == 0.0f);
}

TEST_CASE("letting go of a key does not cut off a note that the song has started since")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 1}) = Note{};
    song.patterns[0].at({0, 2}) = Hold{};
    song.patterns[0].at({0, 3}) = Hold{};
    Player keys(song);
    keys.player.play(startOfSong(song));
    keys.player.sound(0, Note{.pitch = Pitch{72}});
    keys.loudestOfNextStep();
    keys.loudestOfNextStep(); // The song's own note starts here.
    keys.player.letGo(0);
    keys.loudestOfNextStep();
    CHECK(keys.loudestOfNextStep() > 0.01f);
}
