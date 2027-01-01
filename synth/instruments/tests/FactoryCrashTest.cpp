#include "synth/engine/LiveEngine.h"
#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Factory.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

void checkValidControls(const ControlValues& controls, bool allowOscillatorSwitch)
{
    for (const auto& [id, value] : controls) {
        CAPTURE(id);
        if (allowOscillatorSwitch && id == oscillatorSwitch) {
            CHECK((value == ControlValue(std::string(oscillatorIsOn))
                || value == ControlValue(std::string(oscillatorIsOff))));
            continue;
        }
        const auto control = findControl(id);
        REQUIRE(control.has_value());
        CHECK(valueFrom(controlInfo(*control), value).has_value());
    }
}

struct RenderedPreview {
    std::vector<float> left;
    std::vector<float> right;
    float peak = 0;
    float rms = 0;
};

RenderedPreview renderPreview(const Instrument& sound)
{
    auto engine = std::make_unique<LiveEngine>();
    auto song = std::make_shared<Song>(makeNewSong());
    song->instruments = {sound};
    engine->prepare(48000, 480);
    engine->setSong(song);
    REQUIRE(engine->previewDown(0, Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}, .velocity = Velocity{127}}));

    RenderedPreview result;
    constexpr int blocks = 150; // 1.5 seconds of held preview.
    result.left.reserve(blocks * 480);
    result.right.reserve(blocks * 480);
    double sumSquares = 0;
    for (int block = 0; block < blocks; ++block) {
        float left[480], right[480];
        engine->process(left, right, 480);
        for (int frame = 0; frame < 480; ++frame) {
            REQUIRE(std::isfinite(left[frame]));
            REQUIRE(std::isfinite(right[frame]));
            result.peak = std::max({result.peak, std::abs(left[frame]), std::abs(right[frame])});
            sumSquares += double{left[frame]} * left[frame] + double{right[frame]} * right[frame];
        }
        result.left.insert(result.left.end(), left, left + 480);
        result.right.insert(result.right.end(), right, right + 480);
    }
    REQUIRE(engine->previewUp(0));
    float tailLeft[480], tailRight[480];
    engine->process(tailLeft, tailRight, 480);
    CHECK(std::ranges::all_of(tailLeft, [](float s) { return std::isfinite(s); }));
    CHECK(std::ranges::all_of(tailRight, [](float s) { return std::isfinite(s); }));

    result.rms = static_cast<float>(std::sqrt(sumSquares / static_cast<double>(result.left.size() * 2)));
    return result;
}

std::vector<float> normalizedMono(const RenderedPreview& audio)
{
    std::vector<float> mono(audio.left.size());
    float peak = 0;
    for (std::size_t i = 0; i < mono.size(); ++i) {
        mono[i] = 0.5f * (audio.left[i] + audio.right[i]);
        peak = std::max(peak, std::abs(mono[i]));
    }
    if (peak > 0)
        for (float& s : mono)
            s /= peak;
    return mono;
}

} // namespace

TEST_CASE("Factory Crash offers 48 distinct, audible, non-clipping drum accents with Bronze Crash first")
{
    const auto folders = factoryFolders();
    const auto found = std::ranges::find(folders, std::string_view("Crash"), &FactoryFolder::name);
    REQUIRE(found != folders.end());

    const auto& presets = found->presets;
    REQUIRE(presets.size() == 48);
    CHECK(presets.front().sound.name == "Bronze Crash");
    CHECK(&factoryPresets(Family::crash) == &presets);
    CHECK(factoryDefault(Family::crash) == presets.front().sound);

    std::set<std::string> names;
    std::vector<std::vector<float>> waveforms;
    int layered = 0;
    int usesClap = 0;
    int usesMetalOrChime = 0;
    for (const auto& preset : presets) {
        const auto& drum = preset.sound;
        CAPTURE(drum.name);
        CHECK(drum.isDrum);
        CHECK_FALSE(drum.name.empty());
        CHECK(drum.name.size() <= static_cast<std::size_t>(longestInstrumentName));
        CHECK(drum.name.find_first_of("0123456789") == std::string::npos);
        CHECK_FALSE(preset.purpose.empty());
        CHECK(names.insert(drum.name).second);
        CHECK(std::ranges::none_of(builtInPresets(), [&](const Preset& builtIn) {
            return builtIn.sound.name == drum.name;
        }));

        checkValidControls(drum.controls, false);
        for (const auto& other : drum.otherOscillators)
            if (!other.empty())
                checkValidControls(other, true);

        const InstrumentSound patch(drum);
        if (patch.oscillator(1) != nullptr)
            ++layered;
        for (std::size_t osc = 0; osc < mostOscillators; ++osc) {
            const auto* part = patch.oscillator(osc);
            if (!part)
                continue;
            const auto wave = part->choice<Waveform>(Control::waveform);
            if (wave == Waveform::clap)
                ++usesClap;
            if (wave == Waveform::metal || wave == Waveform::chime)
                ++usesMetalOrChime;
            CHECK((*part)[Control::sustain] == doctest::Approx(0.0f));
        }

        const auto preview = renderPreview(drum);
        CHECK(preview.peak > 0.04f);
        CHECK(preview.peak <= 0.95f);
        CHECK(preview.rms > 0.002f);

        auto mono = normalizedMono(preview);
        for (const auto& prior : waveforms) {
            double maxDiff = 0;
            for (std::size_t i = 0; i < mono.size(); ++i)
                maxDiff = std::max(maxDiff, static_cast<double>(std::abs(mono[i] - prior[i])));
            CHECK(maxDiff > 0.02);
        }
        waveforms.push_back(std::move(mono));
    }
    CHECK(layered >= 24);
    CHECK(usesClap >= 12);
    CHECK(usesMetalOrChime >= 12);
}
