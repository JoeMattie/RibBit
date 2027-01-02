#include "synth/instruments/Factory.h"
#include "synth/voices/TrackVoices.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

using namespace iconsequence;

TEST_CASE("Factory Lead offers 107 different playable sounds")
{
    const auto& leads = factoryPresets(Family::lead);
    REQUIRE(leads.size() == 107);
    CHECK(factoryDefault(Family::lead).name == "Copper Saw");

    std::vector<std::vector<float>> notes;
    for (const auto& preset : leads) {
        CAPTURE(preset.sound.name);
        constexpr double framesPerStep = 48000.0 / 8;
        TrackVoices track;
        track.prepare(48000, 0);
        const std::array sounds{InstrumentSound{preset.sound}};
        track.start({Note{.pitch = Pitch{69}}, framesPerStep, 0}, sounds);
        std::vector<float> left(12000), right(12000);
        track.addTo({left, right}, sounds, framesPerStep);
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
