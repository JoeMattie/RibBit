#include "synth/instruments/Factory.h"
#include "synth/voices/SoundScore.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <sstream>
#include <vector>

using namespace iconsequence;

TEST_CASE("Factory folders run from clean tones to rough, moving sounds")
{
    const Instrument sine{.controls = {{"waveform", "sine"}}};
    const Instrument triangle{.controls = {{"waveform", "triangle"}, {"cutoff", 800.0}}};
    const Instrument harsh{.controls = {{"waveform", "tear"}, {"lfo_amount", 95.0}, {"sweep_to_pitch", 36.0},
        {"sweep_to_cutoff", -6.0}, {"sub_level", 80.0}, {"volume", 2.0}}};
    CHECK(soundScore(sine) == soundScore(sine));
    CHECK(soundScore(harsh) == soundScore(harsh));
    CHECK(soundScore(sine) < soundScore(triangle));
    CHECK(soundScore(triangle) + 40 < soundScore(harsh));

    const std::array recipes{factory::kick, factory::snare, factory::hat, factory::crash,
                             factory::bass, factory::lead, factory::pad};
    REQUIRE(factoryFolders().size() == recipes.size());
    for (std::size_t f = 0; f < recipes.size(); ++f) {
        const auto& folder = factoryFolders()[f];
        const auto original = recipes[f]();
        std::vector<double> scores;
        for (const auto& preset : original)
            scores.push_back(std::round(100 * soundScore(preset.sound)));
        std::vector<std::size_t> order(original.size());
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(), [&](auto a, auto b) { return scores[a] < scores[b]; });
        std::ostringstream indices;
        for (auto i : order)
            indices << i << ", ";
        INFO(std::string_view(folder.name) << " " << indices.str());
        REQUIRE(folder.presets.size() == original.size());
        for (std::size_t i = 0; i < order.size(); ++i) {
            const auto& expected = original[order[i]];
            const auto& actual = folder.presets[i];
            CAPTURE(i);
            CAPTURE(expected.sound.name);
            CAPTURE(actual.sound.name);
            CHECK(actual.sound == expected.sound);
            CHECK(actual.purpose == expected.purpose);
        }
    }
}
