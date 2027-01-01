#include "synth/instruments/Factory.h"

#include <doctest/doctest.h>

#include <set>

using namespace iconsequence;

TEST_CASE("Every factory folder has a playable default and unambiguous names")
{
    std::set<std::string> names;
    for (const auto family : {Family::kick, Family::snare, Family::hat, Family::bass, Family::lead, Family::pad}) {
        const auto& presets = factoryPresets(family);
        REQUIRE_FALSE(presets.empty());
        CHECK(&factoryDefault(family) == &presets.front().sound);
        for (const auto& preset : presets) {
            CHECK_FALSE(preset.sound.name.empty());
            CHECK(names.insert(preset.sound.name).second);
            CHECK(preset.sound.isDrum == (family == Family::kick || family == Family::snare || family == Family::hat));
        }
    }
}
