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
    for (int place = 0; place < chainPlaceCount; ++place)
        song.masterEffects.at(place) = echoOf(effectPlaceCount + place);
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
    CHECK(allRacks.back() == Rack::master);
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

TEST_CASE("every effect can stand on Master, and all but a Maximizer among FX 1 to 8")
{
    for (const Effect& effect : {Effect{NoEffect{}}, Effect{Delay{}}, Effect{Reverb{}}, Effect{TrackFilter{}},
             Effect{Eq{}}, Effect{Compressor{}}, Effect{TubeDrive{}}, Effect{Pumper{}}, Effect{Gate{}}}) {
        CAPTURE(effect.index());
        CHECK(canStandIn(effect, Rack::tracks));
        CHECK(canStandIn(effect, Rack::master));
    }
    CHECK_FALSE(canStandIn(Maximizer{}, Rack::tracks));
    CHECK(canStandIn(Maximizer{}, Rack::master));
}
