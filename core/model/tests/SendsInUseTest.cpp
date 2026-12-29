#include "core/model/SendsInUse.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <initializer_list>

using namespace iconsequence;

namespace {

std::array<bool, trackCount> tracks(std::initializer_list<std::size_t> numbers)
{
    std::array<bool, trackCount> all{};
    for (const std::size_t number : numbers)
        all.at(number - 1) = true;
    return all;
}

/// One pattern that plays in the second row.
Song songWithNote(const ControlChanges& changes)
{
    Song song = makeNewSong();
    song.order = {Column{}};
    song.order[0].at(1) = song.patterns.front().id;
    song.patterns.front().automation[SlotPosition{}].changes = changes;
    return song;
}

} // namespace

TEST_CASE("a track uses a place of the rack when it has an amount for it")
{
    Song song = makeNewSong();
    song.tracks[2].sends[4] = Volume{1};
    song.tracks[9].sends[4] = Volume{100};
    song.tracks[5].sends[3] = Volume{100};
    CHECK(tracksThatUse(song, 4) == tracks({3, 10}));
    CHECK(tracksThatUse(song, 7) == tracks({}));
}

TEST_CASE("an automation note that raises an amount counts, in the row where its pattern plays")
{
    CHECK(tracksThatUse(songWithNote({{"track.12.send_5", 30.0}}), 4) == tracks({12}));
    CHECK(tracksThatUse(songWithNote({{"own_track.2.send_5", 30.0}}), 4) == tracks({6}));
    CHECK(tracksThatUse(songWithNote({{"track.12.send_5", 0.0}}), 4) == tracks({}));
    CHECK(tracksThatUse(songWithNote({{"track.12.send_5", 30.0}}), 5) == tracks({}));
    CHECK(tracksThatUse(songWithNote({{"track.12.volume", 30.0}}), 4) == tracks({}));
}
