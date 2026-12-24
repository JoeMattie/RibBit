#include "synth/instruments/ControlTable.h"

#include <doctest/doctest.h>

#include <limits>
#include <set>

using namespace iconsequence;

TEST_CASE("every control has its own id and a default inside its range")
{
    std::set<std::string_view> ids;
    for (const ControlInfo& info : controlTable()) {
        CAPTURE(info.id);
        CHECK(ids.insert(info.id).second);
        CHECK(info.lowest < info.highest);
        CHECK(info.defaultValue >= info.lowest);
        CHECK(info.defaultValue <= info.highest);
        CHECK(findControl(info.id) == info.control);
    }
}

TEST_CASE("an instrument's settings are made safe for the sound thread")
{
    const InstrumentSound sound({.name = "Test", .isDrum = false, .controls = {{"volume", 900.0}, {"from_the_future", 3.0}}});
    CHECK(sound[Control::volume] == 100.0f);
    CHECK(sound[Control::pan] == 0.0f);
}

TEST_CASE("a setting of a kind that the control does not have gets its default")
{
    const InstrumentSound sound(
        {.name = "Newer", .isDrum = false, .controls = {{"volume", "loud"}, {"pan", UnknownValue{"[1, 2]"}}}});
    CHECK(sound[Control::volume] == 80.0f);
    CHECK(sound[Control::pan] == 0.0f);
}

TEST_CASE("a setting that is not a number gets its default")
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinite = std::numeric_limits<double>::infinity();
    const InstrumentSound sound({.name = "Bad", .isDrum = false, .controls = {{"volume", nan}, {"pan", infinite}}});
    CHECK(sound[Control::volume] == 80.0f);
    CHECK(sound[Control::pan] == 0.0f);
}
