#include "synth/instruments/Factory.h"
#include "synth/voices/Voice.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

TEST_CASE("Factory Kick has thirty-two distinct one-shots with Iron Heel first")
{
    const auto& kicks = factoryPresets(Family::kick);
    REQUIRE(kicks.size() == 32);
    CHECK(kicks.front().sound.name == "Iron Heel");

    std::vector<std::vector<float>> hits;
    int layered = 0;
    for (const auto& preset : kicks) {
        const auto& drum = preset.sound;
        CAPTURE(drum.name);
        CHECK(drum.name.find_first_of("0123456789") == std::string::npos);

        const InstrumentSound sound(drum);
        if (const auto* beater = sound.oscillator(1)) {
            CHECK((*beater)[Control::volume] > 0);
            CHECK((*beater)[Control::decay] < sound[Control::decay]);
            ++layered;
        }

        Voice voice;
        voice.prepare(44100);
        voice.start({.pitch = Pitch{60}, .instrument = InstrumentNumber{1}, .velocity = Velocity{127}}, sound, 42);
        std::vector<float> left(3 * 44100), right(3 * 44100);
        voice.addTo({left, right});
        CHECK_FALSE(voice.isActive());
        CHECK(std::ranges::all_of(left, [](float sample) { return std::isfinite(sample); }));
        CHECK(loudestSample(left) > 0.01f);
        CHECK(std::ranges::find(hits, left) == hits.end());
        hits.push_back(std::move(left));
    }
    CHECK(layered >= 5);
}
