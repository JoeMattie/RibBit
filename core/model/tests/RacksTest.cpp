#include "core/model/Racks.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

namespace {

Delay echoOf(int repeats)
{
    return Delay{.repeats = Repeats{repeats}};
}

/// A different effect in each place, by the numbers of the places.
Song songWithAllPlacesFull()
{
    Song song;
    for (int place = 0; place < effectPlaceCount; ++place)
        song.effects.at(place) = echoOf(place);
    for (int place = 0; place < masterPlaceCount; ++place)
        song.masterEffects.at(place) = echoOf(8 + place);
    for (int row = 0; row < rowCount; ++row)
        for (int place = 0; place < groupPlaceCount; ++place)
            song.trackGroups.at(row).effects.at(place) = echoOf(16 + 4 * row + place);
    return song;
}

} // namespace

TEST_CASE("the places of all racks count in one row, and each belongs to one rack")
{
    std::vector<bool> isTaken(allEffectPlaceCount, false);
    for (const Rack rack : allRacks)
        for (int index = 0; index < placesIn(rack); ++index) {
            const int place = firstPlaceOf(rack) + index;
            CAPTURE(place);
            REQUIRE(isPlaceOfEffect(place));
            CHECK_FALSE(isTaken.at(place));
            isTaken.at(place) = true;
            CHECK(rackOf(place) == rack);
            CHECK(numberInRack(place) == index + 1);
        }
    CHECK(isTaken == std::vector<bool>(allEffectPlaceCount, true));
    CHECK_FALSE(isPlaceOfEffect(-1));
    CHECK_FALSE(isPlaceOfEffect(allEffectPlaceCount));

    CHECK(firstPlaceOf(Rack::tracks) == 0);
    CHECK(firstPlaceOf(Rack::master) == 8);
    CHECK(firstPlaceOf(Rack::group1) == 16);
    CHECK(firstPlaceOf(Rack::group4) == 28);
    CHECK(allRacks.front() == Rack::tracks);
    CHECK(allRacks.back() == Rack::master);
}

TEST_CASE("each row of four tracks has a rack, and the buttons for them stand in the order of the rows")
{
    for (int row = 0; row < rowCount; ++row) {
        CAPTURE(row);
        CHECK(rowOfGroup(rackOfGroup(row)) == row);
        CHECK(allRacks.at(row + 1) == rackOfGroup(row));
    }
    CHECK(rowOfGroup(Rack::tracks) == std::nullopt);
    CHECK(rowOfGroup(Rack::master) == std::nullopt);
}

TEST_CASE("the effect in a place is the one that the song has there")
{
    const Song full = songWithAllPlacesFull();
    for (int place = 0; place < allEffectPlaceCount; ++place) {
        CAPTURE(place);
        CHECK(effectAt(full, place) == Effect{echoOf(place)});
        CHECK(allEffectsOf(full).at(place) == Effect{echoOf(place)});

        Song changed = full;
        effectAt(changed, place) = Eq{};
        CHECK(effectAt(changed, place) == Effect{Eq{}});
        effectAt(changed, place) = echoOf(place);
        CHECK(changed == full);
    }
}

TEST_CASE("every effect can stand on Master and on four tracks, and all but a Maximizer among FX 1 to 8")
{
    for (const Effect& effect : {Effect{NoEffect{}}, Effect{Delay{}}, Effect{Reverb{}}, Effect{TrackFilter{}},
             Effect{Eq{}}, Effect{Compressor{}}, Effect{TubeDrive{}}, Effect{Pumper{}}, Effect{Gate{}}}) {
        CAPTURE(effect.index());
        for (const Rack rack : allRacks)
            CHECK(canStandIn(effect, rack));
    }
    for (const Rack rack : allRacks)
        CHECK(canStandIn(Maximizer{}, rack) == (rack != Rack::tracks));
}
