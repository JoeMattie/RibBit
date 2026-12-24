#include "synth/instruments/ControlTable.h"

#include <doctest/doctest.h>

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
