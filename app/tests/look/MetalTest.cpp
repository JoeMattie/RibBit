#include "app.h"
#include "look/Metal.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;

TEST_CASE("the higher a pitch, the closer together are the lights of the metal in its part")
{
    const auto lightsIn = [](const std::vector<int>& pitches, float from, float to) { // How often dark turns to light.
        const look::Lights lights{pitches};
        int count = 0;
        for (auto across = from; across < to; across += 0.001f)
            count += lights.at(across) <= 0 && lights.at(across + 0.001f) > 0 ? 1 : 0;
        return count;
    };
    const auto low = lightsIn({0, 24, 48}, 0, 0.33f), middle = lightsIn({0, 24, 48}, 0.33f, 0.67f),
               high = lightsIn({0, 24, 48}, 0.67f, 1);
    CHECK(low < middle);
    CHECK(middle < high);
    CHECK(lightsIn({48, 24, 0}, 0, 0.33f) > lightsIn({48, 24, 0}, 0.67f, 1)); // In the order in which they play.
    CHECK(lightsIn({0, 3, 7}, 0, 1) < lightsIn({0, 12, 24}, 0, 1));
    CHECK(lightsIn({-24, 0}, 0, 1) == lightsIn({0, 24}, 0, 1)); // The lowest pitch counts, not the one in the name.
}

TEST_CASE("the lights of the metal are calm when there is only one pitch")
{
    const look::Lights none{std::vector<int>{}};
    CHECK(none.areCalm());
    for (const auto& onePitch : {std::vector{0}, {12}, {-5}, {7, 7, 7}}) {
        const look::Lights lights{onePitch};
        CHECK(lights.areCalm());
        for (const auto across : {-0.2f, 0.0f, 0.3f, 0.9f, 1.2f})
            CHECK(lights.at(across) == none.at(across));
    }
    for (const auto across : {-0.2f, 0.0f, 0.3f, 0.9f, 1.2f})
        CHECK(none.at(across) == doctest::Approx(look::lightAt(across)));
    CHECK_FALSE(look::Lights{std::vector{0, 7}}.areCalm());
}

TEST_CASE("the lights go on evenly beside the metal and between two pitches")
{
    for (const auto& pitches : {std::vector{0, 4, 7}, {0, 84}, {-84, 84, -84, 84, 0}, {0}}) {
        const look::Lights lights{pitches};
        for (auto across = -0.3f; across < 1.3f; across += 0.0001f)
            CHECK(std::abs(lights.at(across + 0.0001f) - lights.at(across)) < 0.04f); // So there is no edge in them.
    }
}

TEST_CASE("the look knows what the arpeggiator of each instrument runs through")
{
    Song song;
    song.instruments.resize(4);
    const auto set = [&](size_t index, const std::string& control, const ControlValue& value) {
        song.instruments[index].controls[control] = value;
    };
    set(1, "arpeggio", std::string{"on"});
    set(2, "arpeggio", std::string{"on"});
    set(2, "arpeggio_1", -5.0);
    set(2, "arpeggio_2", std::string{"off"});
    set(2, "arpeggio_4", 7.0);
    set(2, "arpeggio_5", 7.0);
    set(3, "arpeggio", std::string{"on"});
    set(3, "arpeggio_1", std::string{"off"});
    set(0, "arpeggio_2", 4.0); // Its Arp is off.
    const auto arps = look::instrumentArps(song);
    CHECK(arps[0].empty());
    CHECK(arps[1] == std::vector{0});
    CHECK(arps[2] == std::vector{-5, 7, 7});
    CHECK(arps[3] == std::vector{0});
    CHECK(arps[4].empty());
}
