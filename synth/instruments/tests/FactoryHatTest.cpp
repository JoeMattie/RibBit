#include "synth/instruments/Factory.h"
#include "synth/voices/Voice.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

std::vector<float> hit(const InstrumentSound& sound, Pitch pitch)
{
    Voice voice;
    voice.prepare(48000);
    voice.start(Note{.pitch = pitch}, sound, 1);
    std::vector<float> left(9600), right(9600);
    voice.addTo({left, right});
    return left;
}

} // namespace

TEST_CASE("Factory Hat offers thirty-two distinct playable drums with Crisp Closed first")
{
    const auto& hats = factoryPresets(Family::hat);
    REQUIRE(hats.size() == 32);
    CHECK(hats.front().sound.name == "Crisp Closed");
    CHECK(factoryDefault(Family::hat) == hats.front().sound);

    std::set<std::string> names;
    std::set<std::vector<float>> hits;
    int layered = 0;
    for (const auto& preset : hats) {
        const Instrument& hat = preset.sound;
        CAPTURE(hat.name);
        CHECK(hat.isDrum);
        CHECK_FALSE(hat.name.empty());
        CHECK(hat.name.find_first_of("0123456789") == std::string::npos);
        CHECK(names.insert(hat.name).second);

        const InstrumentSound sound(hat);
        if (sound.oscillator(1))
            ++layered;
        const auto left = hit(sound, Pitch{60});
        CHECK(left == hit(sound, Pitch{72}));
        REQUIRE(std::ranges::all_of(left, [](float sample) { return std::isfinite(sample); }));
        CHECK(loudestSample(left) > 0.001f);
        CHECK(hits.insert(left).second);
    }
    CHECK(layered >= 3);
}
