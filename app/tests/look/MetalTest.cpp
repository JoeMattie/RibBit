#include "app.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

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
