#include "synth/engine/LiveEngine.h"
#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Factory.h"
#include "synth/mix/StereoBlock.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using namespace iconsequence;

namespace {

struct ExpectedFolder {
    std::string_view name;
    Family family;
    std::size_t count;
    bool isDrum;
    std::vector<std::string_view> preserved;
};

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

std::string lowercase(std::string_view text)
{
    std::string out(text);
    for (char& ch : out)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return out;
}

void checkNoThirdPartyBrand(std::string_view text)
{
    static constexpr std::array<std::string_view, 23> brands{
        "moog", "juno", "wurli", "wurlitzer", "rhodes", "hammond", "roland",
        "korg", "yamaha", "fender", "oberheim", "prophet", "minimoog", "clavinet",
        "nintendo", "game boy", "gameboy", "sega", "atari", "commodore", "playstation", "xbox", "amiga",
    };
    const std::string lower = lowercase(text);
    for (const std::string_view brand : brands) {
        CAPTURE(brand);
        CHECK(lower.find(brand) == std::string::npos);
    }
}

struct AudioMetrics {
    float peak = 0;
    float rms = 0;
    float first10ms = 0;
    float after250ms = 0;
    std::vector<float> signature;
};

AudioMetrics auditHoldPreview(const Instrument& sound)
{
    auto engine = std::make_unique<LiveEngine>();
    auto song = std::make_shared<Song>(makeNewSong());
    song->instruments = {sound};
    engine->prepare(48000, 480);
    engine->setSong(song);
    REQUIRE(engine->previewDown(0, Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}, .velocity = Velocity{127}}));

    AudioMetrics metrics;
    constexpr int holdBlocks = 60; // 0.6 s held preview.
    metrics.signature.reserve(holdBlocks * 48);
    double sumSquares = 0;
    std::size_t totalSamples = 0;
    for (int block = 0; block < holdBlocks; ++block) {
        float left[480], right[480];
        engine->process(left, right, 480);
        if (block == 0)
            metrics.first10ms = std::max(loudestSample(left), loudestSample(right));
        if (block >= 25)
            metrics.after250ms = std::max({metrics.after250ms, loudestSample(left), loudestSample(right)});
        for (int frame = 0; frame < 480; ++frame) {
            REQUIRE(std::isfinite(left[frame]));
            REQUIRE(std::isfinite(right[frame]));
            metrics.peak = std::max({metrics.peak, std::abs(left[frame]), std::abs(right[frame])});
            sumSquares += double{left[frame]} * left[frame] + double{right[frame]} * right[frame];
            ++totalSamples;
            if (frame % 10 == 0)
                metrics.signature.push_back(0.5f * (left[frame] + right[frame]));
        }
    }
    REQUIRE(engine->previewUp(0));
    for (int block = 0; block < 4; ++block) {
        float left[480], right[480];
        engine->process(left, right, 480);
        for (int frame = 0; frame < 480; ++frame) {
            REQUIRE(std::isfinite(left[frame]));
            REQUIRE(std::isfinite(right[frame]));
            metrics.peak = std::max({metrics.peak, std::abs(left[frame]), std::abs(right[frame])});
        }
    }
    if (std::ranges::find(builtInPresets(), sound, &Preset::sound) != builtInPresets().end()) {
        float left[480], right[480];
        for (int block = 0; block < 300; ++block)
            engine->process(left, right, 480);
        CHECK(loudestSample(left) < 0.0001f);
        CHECK(loudestSample(right) < 0.0001f);
    }
    metrics.rms = static_cast<float>(std::sqrt(sumSquares / static_cast<double>(totalSamples * 2)));
    float sigPeak = 0;
    for (float s : metrics.signature)
        sigPeak = std::max(sigPeak, std::abs(s));
    if (sigPeak > 0)
        for (float& s : metrics.signature)
            s /= sigPeak;
    return metrics;
}

} // namespace

TEST_CASE("Every factory folder has exact counts, preserved Test 81 names, and valid non-clipping audio")
{
    const std::array expected{
        ExpectedFolder{"Kick", Family::kick, 64, true,
            {"Iron Heel", "Brick Punch", "Snap Hammer", "Oak Beater", "Steel Toe", "Short Knock", "Dry Tap",
                "Hollow Box", "Felt Thud", "Soft Pillow", "Round Boom", "Deep Drop", "Long Sub", "Rubber Bounce",
                "Laser Stomp", "Dusty Boot", "Fuzz Floor", "Bit Crunch", "Tin Thump", "Thunder Roll"}},
        ExpectedFolder{"Snare", Family::snare, 64, true,
            {"Copper Crack", "Maple Thump", "Steel Pop", "Brick Wall", "Velvet Tap", "Paper Flick", "Brush Sweep",
                "Wire Hiss", "Tight Collar", "Deep Pocket", "Tin Roof", "Neon Snap", "Glass Rim", "Hollow Shell",
                "Loose Lugs", "Dust Cloud", "Short Fuse", "Thunder Drum", "Arcade Zip", "Frozen Lake"}},
        ExpectedFolder{"Hat", Family::hat, 64, true,
            {"Crisp Closed", "Pin Tick", "Dust Puff", "Paper Cut", "Velvet Pedal", "Dry Sand", "Steel Snap",
                "Brass Knock", "Chrome Bite", "Tin Clack", "Glass Chip", "Wire Rattle", "Hollow Tick", "Bright Sizzle",
                "Loose Chain", "Half Open", "Air Brush", "Dark Wash", "Open Brass", "Long Shimmer"}},
        ExpectedFolder{"Crash", Family::crash, 64, true, {"Bronze Crash"}},
        ExpectedFolder{"Bass", Family::bass, 160, false,
            {"Velvet Bass", "Pure Sub", "Hollow Square", "Muted Thumb", "Rubber Pluck", "Glass String", "Picked Saw",
                "Pinched Pulse", "Brass Steps", "Reed Growl", "Organ Pedal", "Choir Bloom", "Ripped Cone", "Acid Snap",
                "Rising Wah", "Slow Swell", "Tremolo Throb", "Rolling Filter", "Detuned Drift", "Falling Sub", "Synth Glide"}},
        ExpectedFolder{"Lead", Family::lead, 128, false,
            {"Copper Saw", "Hollow Reed", "Glass Pin", "Arcade Pulse", "Velvet Fifth", "Neon Brass", "Rain Drop",
                "Thin Wire", "Twin Peaks", "Paper Flute", "Chrome Bell", "Nasal Buzz", "Soft Beacon", "Electric Bow",
                "Stair Crunch", "Amber Pluck", "Ghost Whistle", "Split Octave", "Radar Sweep", "Burning Saw", "Chiptune Pulse"}},
        ExpectedFolder{"Pad", Family::pad, 36, false,
            {"Velvet Strings", "Glass Choir", "Low Lantern", "Reed Swell", "Silver Fifth", "Soft Organ",
                "Breathing Brass", "Distant Bells", "Hollow Flutes", "Trembling Silk", "Frosted Pulse", "Wind Pipes",
                "Tape Choir", "Deep Current", "Spinning Glass", "Bit Veil", "Muted Horns", "Cathedral Air",
                "Copper Halo", "Fading Stars"}},
        ExpectedFolder{"Arp", Family::arp, 64, false,
            {"Stepped Arp", "Octave Runner", "Pixel Arp", "Minor Arp", "Octave Arp", "Signal Flag",
                "Chip Major", "Slow Lantern", "Arcade Major", "Arcade Minor"}},
    };

    const auto folders = factoryFolders();
    REQUIRE(folders.size() == expected.size());

    std::set<std::string> names;
    std::vector<const Instrument*> previous;
    std::vector<std::vector<float>> signatures;
    std::size_t total = 0;
    float overallMinPeak = std::numeric_limits<float>::max();
    float overallMaxPeak = 0;
    float overallMinRms = std::numeric_limits<float>::max();
    float overallMaxRms = 0;

    for (std::size_t index = 0; index < folders.size(); ++index) {
        const auto& folder = folders[index];
        const auto& want = expected[index];
        const std::string folderName(folder.name);
        CAPTURE(folderName);
        CHECK(std::string_view(folder.name) == want.name);
        CHECK(folder.presets.size() == want.count);
        CHECK(factoryDefault(want.family).name == want.preserved.front());
        CHECK(&factoryPresets(want.family) == &folder.presets);
        total += folder.presets.size();

        for (const auto name : want.preserved)
            CHECK(std::ranges::any_of(folder.presets, [name](const Preset& preset) { return preset.sound.name == name; }));

        float folderMinPeak = std::numeric_limits<float>::max();
        float folderMaxPeak = 0;
        float folderMinRms = std::numeric_limits<float>::max();
        float folderMaxRms = 0;
        for (std::size_t i = 0; i < folder.presets.size(); ++i) {
            const auto& preset = folder.presets[i];
            const auto& sound = preset.sound;
            CAPTURE(sound.name);
            CHECK_FALSE(sound.name.empty());
            CHECK(sound.name.size() <= static_cast<std::size_t>(longestInstrumentName));
            CHECK(sound.name.find_first_of("0123456789") == std::string::npos);
            CHECK_FALSE(preset.purpose.empty());
            checkNoThirdPartyBrand(sound.name);
            checkNoThirdPartyBrand(preset.purpose);
            CHECK(names.insert(sound.name).second);
            CHECK(std::ranges::none_of(previous, [&](const Instrument* other) {
                return sound.isDrum == other->isDrum && sound.synthVersion == other->synthVersion
                    && sound.controls == other->controls && sound.otherOscillators == other->otherOscillators;
            }));
            previous.push_back(&sound);
            CHECK(sound.isDrum == want.isDrum);

            checkValidControls(sound.controls, false);
            for (const auto& other : sound.otherOscillators)
                if (!other.empty())
                    checkValidControls(other, true);

            const auto metrics = auditHoldPreview(sound);
            folderMinPeak = std::min(folderMinPeak, metrics.peak);
            folderMaxPeak = std::max(folderMaxPeak, metrics.peak);
            folderMinRms = std::min(folderMinRms, metrics.rms);
            folderMaxRms = std::max(folderMaxRms, metrics.rms);

            CHECK(metrics.peak > 0.04f);
            CHECK(metrics.peak <= 0.90f);
            CHECK(metrics.rms > 0.0015f);

            for (const auto& prior : signatures)
                CHECK_FALSE(std::ranges::equal(metrics.signature, prior,
                    [](float a, float b) { return std::abs(a - b) <= 0.02f; }));
            signatures.push_back(metrics.signature);
        }
        overallMinPeak = std::min(overallMinPeak, folderMinPeak);
        overallMaxPeak = std::max(overallMaxPeak, folderMaxPeak);
        overallMinRms = std::min(overallMinRms, folderMinRms);
        overallMaxRms = std::max(overallMaxRms, folderMaxRms);
        MESSAGE(folderName << ": count=" << folder.presets.size() << " peak=[" << folderMinPeak << ", " << folderMaxPeak
                           << "] rms=[" << folderMinRms << ", " << folderMaxRms << "]");
    }
    MESSAGE("Total presets=" << total << " peak=[" << overallMinPeak << ", " << overallMaxPeak << "] rms=["
                             << overallMinRms << ", " << overallMaxRms << "]");
    CHECK(total == 644);
    for (const auto& preset : builtInPresets()) {
        CAPTURE(preset.sound.name);
        CHECK(std::ranges::count_if(previous, [&](const Instrument* sound) { return *sound == preset.sound; }) == 1);
    }
}

TEST_CASE("Factory Arp collects every sound with its arpeggiator enabled")
{
    const auto folders = factoryFolders();
    REQUIRE(folders.size() == 8);
    REQUIRE(std::string_view(folders.back().name) == "Arp");
    REQUIRE(folders.back().presets.size() == 64);
    for (const auto& folder : folders) {
        for (const auto& preset : folder.presets) {
            CAPTURE(preset.sound.name);
            const auto& controls = preset.sound.controls;
            const auto arp = controls.find("arpeggio");
            const bool enabled = arp != controls.end() && arp->second == ControlValue{"on"};
            CHECK(enabled == (&folder == &folders.back()));
        }
    }
}

TEST_CASE("Factory Bass chip plucks strike within 10 ms and fade within 250 ms while held")
{
    constexpr std::array<std::string_view, 32> plucks{
        "Needle Pop", "Bit Skip", "Pin Drop", "Pulse Pebble", "Square Tap", "Block Hop", "Box Step", "Brick Flick",
        "Dew Drop", "Wood Chip", "Soft Mallet", "Stair Hop", "Saw Dart", "Saw Spring", "Zip Tooth", "Rasp Pick",
        "FM Pearl", "FM Clink", "FM Knock", "FM Spark", "Thumb Slap", "Wire Slap", "Fret Snap", "Palm Pop",
        "Pogo Bit", "Gum Drop", "Coil Jump", "Skip Stone", "Tick Tack", "Short Circuit", "Tiny Tread", "Chop Stick",
    };
    const auto& bass = factoryPresets(Family::bass);
    for (const auto name : plucks) {
        CAPTURE(name);
        const auto found = std::ranges::find_if(bass, [name](const Preset& p) { return p.sound.name == name; });
        REQUIRE(found != bass.end());
        const auto metrics = auditHoldPreview(found->sound);
        CHECK(metrics.first10ms > metrics.peak * 0.5f);
        CHECK(metrics.after250ms < metrics.peak * 0.01f);
    }
}

TEST_CASE("Factory Bass gated plucks keep their attack and sustain when Length is off")
{
    const auto& bass = factoryPresets(Family::bass);
    for (const std::string_view name : {"Block Hop", "Box Step", "Dew Drop", "Saw Spring", "Pogo Bit", "Gum Drop"}) {
        CAPTURE(name);
        const auto found = std::ranges::find_if(bass, [name](const Preset& p) { return p.sound.name == name; });
        REQUIRE(found != bass.end());
        const auto& sound = found->sound;
        const OscillatorSound settings{sound.controls, sound.sound};
        CHECK_FALSE(settings.choice<bool>(Control::lengthSync));
        CHECK(settings[Control::lengthMs] >= 60);
        CHECK(settings[Control::lengthMs] <= 120);

        auto ungated = sound;
        ungated.controls.erase("length_ms");
        const auto gated = auditHoldPreview(sound);
        const auto held = auditHoldPreview(ungated);
        CHECK(gated.first10ms == held.first10ms);
        CHECK(gated.after250ms < gated.peak * 0.01f);
        CHECK(held.after250ms > held.peak * 0.1f);
    }
}
