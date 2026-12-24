// Notes from the keyboard, played over a song.

#include "synth/engine/SongPlayer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <vector>

using namespace iconsequence;

TEST_CASE("letting go of a key does not cut off a note that the song has started since")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 1}) = Note{};
    const PlayableSong playable(std::make_shared<const Song>(song));
    SongPlayer player(48000);
    std::vector<float> left(6000);
    std::vector<float> right(6000);
    const auto loudestOfNextStep = [&] {
        player.render(playable, {left, right});
        return std::ranges::max(left);
    };
    player.play(startOfSong(song));
    player.sound(0, Note{.pitch = Pitch{72}});
    loudestOfNextStep();
    loudestOfNextStep(); // The song's own note starts here.
    player.letGo(0);
    loudestOfNextStep();
    CHECK(loudestOfNextStep() > 0.01f);
}
