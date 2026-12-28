#include "synth/mix/WatchedCompressors.h"

#include <doctest/doctest.h>

using namespace iconsequence;

TEST_CASE("a picture gets the most since the last one, and what was last goes on until something new comes")
{
    WatchedCompressors watched;
    watched.watch(true);
    CHECK(watched.take() == SquashOfPlaces{});
    watched.show(2, {.most = 3, .last = 3});
    watched.show(2, {.most = 8, .last = 6});
    watched.show(2, {.most = 6, .last = 4});
    watched.show(5, {.most = 1, .last = 1});
    CHECK(watched.take() == SquashOfPlaces{0, 0, 8, 0, 0, 1});
    CHECK(watched.take() == SquashOfPlaces{0, 0, 4, 0, 0, 1});
    CHECK(watched.take() == SquashOfPlaces{0, 0, 4, 0, 0, 1});
    watched.show(2, {.most = 3, .last = 2});
    CHECK(watched.take() == SquashOfPlaces{0, 0, 3, 0, 0, 1});
    watched.show(2, {});
    CHECK(watched.take() == SquashOfPlaces{0, 0, 0, 0, 0, 1});
    watched.clear();
    CHECK(watched.take() == SquashOfPlaces{});
}

TEST_CASE("compressors that are watched again begin without what was shown before")
{
    WatchedCompressors watched;
    CHECK_FALSE(watched.areWatched());
    watched.watch(true);
    CHECK(watched.areWatched());
    watched.show(0, {.most = 5, .last = 5});
    watched.watch(true); // Nothing new.
    CHECK(watched.take()[0] == 5);

    watched.watch(false);
    watched.show(0, {.most = 7, .last = 7}); // From a block that had begun before.
    CHECK(watched.take() == SquashOfPlaces{});
    watched.watch(true);
    CHECK(watched.take() == SquashOfPlaces{});
}
