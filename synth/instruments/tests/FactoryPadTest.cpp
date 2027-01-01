#include "synth/instruments/Factory.h"

#include "synth/engine/LiveEngine.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

using namespace iconsequence;

TEST_CASE("Pad offers thirty-two distinct sounds with Velvet Strings first")
{
    const auto& pads = factoryPresets(Family::pad);
    REQUIRE(pads.size() == 32);
    CHECK(factoryDefault(Family::pad).name == "Velvet Strings");

    std::vector<std::vector<float>> previews;
    for (const auto& pad : pads) {
        CAPTURE(pad.sound.name);
        CHECK(pad.sound.name.find_first_of("0123456789") == std::string::npos);
        CHECK_FALSE(pad.purpose.empty());
        CHECK(std::ranges::count_if(pads, [&](const Preset& other) {
            return pad.sound.controls == other.sound.controls
                && pad.sound.otherOscillators == other.sound.otherOscillators;
        }) == 1);

        auto engine = std::make_unique<LiveEngine>();
        auto song = std::make_shared<Song>(makeNewSong());
        song->instruments = {pad.sound};
        engine->prepare(48000, 480);
        engine->setSong(song);
        REQUIRE(engine->previewDown(0, Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}}));
        std::vector<float> samples;
        for (int block = 0; block < 50; ++block) {
            float left[480], right[480];
            engine->process(left, right, 480);
            samples.insert(samples.end(), left, left + 480);
            samples.insert(samples.end(), right, right + 480);
        }
        CHECK(std::ranges::all_of(samples, [](float v) { return std::isfinite(v); }));
        CHECK(std::ranges::any_of(samples, [](float v) { return std::abs(v) > 0.001f; }));
        CHECK(std::ranges::find(previews, samples) == previews.end());
        previews.push_back(std::move(samples));
    }
}
