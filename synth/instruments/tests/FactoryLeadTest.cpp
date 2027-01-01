#include "synth/instruments/Factory.h"
#include "synth/voices/Voice.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

using namespace iconsequence;

TEST_CASE("Lead offers sixty-four different playable sounds starting with Copper Saw")
{
    const auto& leads = factoryPresets(Family::lead);
    REQUIRE(leads.size() == 64);
    CHECK(factoryDefault(Family::lead).name == "Copper Saw");

    std::vector<std::vector<float>> notes;
    for (const auto& preset : leads) {
        CAPTURE(preset.sound.name);
        Voice voice;
        voice.prepare(48000);
        const InstrumentSound sound{preset.sound};
        voice.start({.pitch = Pitch{69}}, sound, 1);
        std::vector<float> left(12000), right(12000);
        voice.addTo({left, right});
        REQUIRE(std::ranges::all_of(left, [](float sample) { return std::isfinite(sample); }));
        const auto peak = loudestSample(left);
        REQUIRE(peak > 0.001f);
        for (auto& sample : left)
            sample /= peak;
        for (const auto& previous : notes)
            CHECK_FALSE(std::ranges::equal(left, previous, [](float a, float b) { return std::abs(a - b) < 0.001f; }));
        notes.push_back(std::move(left));
    }
}
