#include "synth/instruments/Factory.h"
#include "synth/voices/Voice.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

TEST_CASE("Factory Snare offers thirty-two distinct drum hits with Copper Crack first")
{
    const auto& presets = factoryPresets(Family::snare);
    REQUIRE(presets.size() == 32);
    CHECK(presets.front().sound.name == "Copper Crack");
    CHECK(factoryDefault(Family::snare) == presets.front().sound);

    std::set<std::string> names;
    std::vector<std::vector<float>> hits;
    int layered = 0;
    for (const auto& preset : presets) {
        const auto& sound = preset.sound;
        CAPTURE(sound.name);
        CHECK(sound.isDrum);
        CHECK_FALSE(sound.name.empty());
        CHECK(sound.name.find_first_of("0123456789") == std::string::npos);
        CHECK(names.insert(sound.name).second);
        if (std::ranges::any_of(sound.otherOscillators, isOn))
            ++layered;

        Voice voice;
        voice.prepare(44100);
        const InstrumentSound patch(sound);
        voice.start({.pitch = Pitch{60}, .instrument = InstrumentNumber{1}, .velocity = Velocity{127}}, patch, 42);
        std::vector<float> left(44100), right(44100);
        voice.addTo({left, right});
        CHECK(std::ranges::all_of(left, [](float sample) { return std::isfinite(sample); }));
        CHECK(loudestSample(left) > 0.01f);
        CHECK(left.back() == 0.0f);
        CHECK(std::ranges::find(hits, left) == hits.end());
        hits.push_back(std::move(left));
    }
    CHECK(layered >= 3);
}
