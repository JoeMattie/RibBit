#include "synth/instruments/Factory.h"

#include <doctest/doctest.h>

#include <set>
#include <string>
#include <string_view>
#include <vector>

using namespace iconsequence;

TEST_CASE("Every factory folder has a playable default and unambiguous names")
{
    const auto folders = factoryFolders();
    const std::vector<std::string_view> expectedNames{"Kick", "Snare", "Hat", "Crash", "Bass", "Lead", "Pad"};
    REQUIRE(folders.size() == expectedNames.size());

    std::set<std::string> names;
    std::size_t total = 0;
    for (std::size_t index = 0; index < folders.size(); ++index) {
        const auto& folder = folders[index];
        CHECK(std::string_view(folder.name) == expectedNames[index]);
        const std::size_t expectedCount = std::string_view(folder.name) == "Crash" ? 48 : 20;
        REQUIRE(folder.presets.size() == expectedCount);
        const auto family = static_cast<Family>(index);
        CHECK(&factoryDefault(family) == &folder.presets.front().sound);
        CHECK(&factoryPresets(family) == &folder.presets);
        total += folder.presets.size();
        const bool isDrumFolder = index < 4;
        for (const auto& preset : folder.presets) {
            CAPTURE(folder.name);
            CAPTURE(preset.sound.name);
            CHECK_FALSE(preset.sound.name.empty());
            CHECK(names.insert(preset.sound.name).second);
            CHECK(preset.sound.isDrum == isDrumFolder);
        }
    }
    CHECK(total == 168);
}
