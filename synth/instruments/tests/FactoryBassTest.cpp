#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Factory.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;

TEST_CASE("Bass offers sixty-four distinct patches starting with Velvet Bass")
{
    const auto& presets = factoryPresets(Family::bass);
    REQUIRE(presets.size() == 64);
    CHECK(factoryDefault(Family::bass).name == "Velvet Bass");

    std::vector<ControlValues> previous;
    for (const auto& preset : presets) {
        const auto& sound = preset.sound;
        CAPTURE(sound.name);
        CHECK(std::ranges::none_of(builtInPresets(), [&](const Preset& original) {
            return original.sound.name == sound.name;
        }));
        CHECK(std::ranges::find(previous, sound.controls) == previous.end());
        previous.push_back(sound.controls);
        for (const auto& [id, value] : sound.controls) {
            CAPTURE(id);
            const auto control = findControl(id);
            REQUIRE(control.has_value());
            CHECK(valueFrom(controlInfo(*control), value).has_value());
        }
    }
}
