#include "synth/mix/WatchedPlaces.h"

#include <doctest/doctest.h>

using namespace iconsequence;

TEST_CASE("a picture gets the most since the last one, and what was last goes on until something new comes")
{
    WatchedPlaces watched;
    watched.watch(true);
    CHECK(watched.take() == LoudnessOfPlaces{});
    watched.show(2, 3, 3);
    watched.show(2, 8, 6);
    watched.show(2, 6, 4);
    watched.show(5, 1, 1);
    CHECK(watched.take() == LoudnessOfPlaces{0, 0, 8, 0, 0, 1});
    CHECK(watched.take() == LoudnessOfPlaces{0, 0, 4, 0, 0, 1});
    CHECK(watched.take() == LoudnessOfPlaces{0, 0, 4, 0, 0, 1});
    watched.show(2, 3, 2);
    CHECK(watched.take() == LoudnessOfPlaces{0, 0, 3, 0, 0, 1});
    watched.show(2, 0, 0);
    CHECK(watched.take() == LoudnessOfPlaces{0, 0, 0, 0, 0, 1});
    watched.clear();
    CHECK(watched.take() == LoudnessOfPlaces{});
}

TEST_CASE("a look at what is now takes nothing away from the next picture")
{
    WatchedPlaces watched;
    watched.show(2, 8, 6);
    CHECK(watched.look() == CutoffOfPlaces{}); // Nobody watches.
    watched.watch(true);
    watched.show(2, 8, 6);
    CHECK(watched.look() == CutoffOfPlaces{0, 0, 6});
    CHECK(watched.look() == CutoffOfPlaces{0, 0, 6});
    CHECK(watched.take() == LoudnessOfPlaces{0, 0, 8});
}

TEST_CASE("places that are watched again begin without what was shown before")
{
    WatchedPlaces watched;
    CHECK_FALSE(watched.areWatched());
    watched.watch(true);
    CHECK(watched.areWatched());
    watched.show(0, 5, 5);
    watched.watch(true); // Nothing new.
    CHECK(watched.take()[0] == 5);

    watched.watch(false);
    watched.show(0, 7, 7); // From a block that had begun before.
    CHECK(watched.take() == LoudnessOfPlaces{});
    watched.watch(true);
    CHECK(watched.take() == LoudnessOfPlaces{});
}
