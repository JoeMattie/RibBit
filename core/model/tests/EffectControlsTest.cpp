#include "core/model/Automation.h"
#include "core/model/EffectControls.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <string_view>

using namespace iconsequence;

namespace {

const std::array<Effect, 21> kinds{NoEffect{}, Delay{}, Reverb{}, TrackFilter{}, Eq{}, Compressor{}, TubeDrive{},
    Pumper{}, Gate{}, Tremolo{}, Amp{}, Fuzz{}, Crusher{}, Distortion{}, RingMod{}, Chorus{}, Flanger{}, Maximizer{}, TinySpeaker{}, Stutter{}, Vinyl{}};

} // namespace

TEST_CASE("each setting is read from its own kind of effect and written there, and leaves every other effect alone")
{
    for (const EffectControl& control : effectControls()) {
        CAPTURE(control.kind);
        CAPTURE(control.setting);
        int found = 0;
        for (const Effect& usual : kinds) {
            const auto before = control.valueIn(usual);
            const int another = before == control.highest ? control.lowest : control.highest;
            Effect changed = usual;
            control.write(changed, another);
            CHECK((changed == usual) == !before);
            if (!before)
                continue;
            ++found;
            CHECK(control.valueIn(changed) == another);
            control.write(changed, control.highest + 1);
            CHECK(control.valueIn(changed) == control.highest);
            control.write(changed, *before);
            CHECK(changed == usual); // So nothing else has moved.
        }
        CHECK(found == 1);
    }
}

TEST_CASE("each setting has a name of its own that an automation note can hold")
{
    std::set<std::string> names;
    for (std::size_t index = 0; index < effectControls().size(); ++index) {
        const EffectControl& control = effectControls()[index];
        const std::string text = "effect.8." + std::string(control.kind) + "." + std::string(control.setting);
        CAPTURE(text);
        const auto name = ControlName::from(text);
        REQUIRE(name);
        CHECK(findEffectControl(name->kind, name->setting) == index);
        names.insert(text);
    }
    CHECK(names.size() == effectControlCount);
    CHECK(findEffectControl("filter", "volume") == std::nullopt);
    CHECK(findEffectControl("chorus", "volume") == std::nullopt);
    CHECK(findEffectControl("eq", "band.6.type") == std::nullopt);
}

TEST_CASE("a note holds the number itself, as the song file does, and a word for a button")
{
    const std::string on = "on", band = "band";
    for (const EffectControl& control : effectControls()) {
        CAPTURE(control.kind);
        CAPTURE(control.setting);
        for (const int value : {control.lowest, control.lowest + 1, control.highest})
            CHECK(control.from(control.stored(value)) == value);
        CHECK(control.from(UnknownValue{"[]"}) == std::nullopt);
        const bool isNumber = control.words.empty();
        CHECK(std::holds_alternative<double>(control.stored(control.highest)) == isNumber);
        const std::set<std::string_view> switches{
            "on", "gap_sync", "ping_pong", "sync", "steps", "freeze", "auto_gain", "follow_notes", "warm", "through_zero", "stop"};
        const bool isSwitch = switches.contains(control.setting)
            || (control.kind == "stutter" && (control.setting == "hold" || control.setting == "reverse"
                || control.setting == "chop"));
        CHECK(control.from(on).has_value() == isSwitch);
        CHECK(control.from(band).has_value() == (control.setting == "type"));
        const double longest = control.kind == "filter" ? 128 : control.kind == "flanger" ? 64 :
            (control.kind == "ring_mod" || control.kind == "chorus" ? 32 : 16);
        const double highest =
            control.isStepLength ? longest : static_cast<double>(control.highest) / control.partsInOne;
        CHECK(control.from(static_cast<double>(control.lowest - 1) / control.partsInOne) == std::nullopt);
        CHECK(control.from(highest + 1.0 / control.partsInOne) == std::nullopt);
        CHECK(control.from(highest).has_value() == isNumber);
        CHECK((isNumber || control.slides == SlideBy::jump));
    }
    const auto called = [](std::string_view kind, std::string_view setting) -> const EffectControl& {
        return effectControls()[findEffectControl(kind, setting).value()];
    };
    CHECK(called("filter", "cutoff").from(400.4) == 400);
    CHECK(called("filter", "cutoff").stored(400) == ControlValue(400.0));
    CHECK(called("reverb", "gap_steps").stored(15) == ControlValue(1.5));
    CHECK(called("delay", "left").from(1.0 / 3) == EchoSteps{1, 3}.place());
    CHECK(called("delay", "right").stored(EchoSteps{8, 3}.place()) == ControlValue(8.0 / 3));
    CHECK(called("delay", "right").stored(EchoSteps{5}.place()) == ControlValue(5.0));
    CHECK(called("delay", "left").from(0.2) == std::nullopt);
    CHECK(called("delay", "left").from(16.1) == std::nullopt);
    CHECK(called("filter", "speed_steps").from(1.0 / 3) == WobbleSteps{1, 3}.place());
    CHECK(called("filter", "speed_steps").stored(WobbleSteps{64}.place()) == ControlValue(64.0));
    CHECK(called("filter", "speed_steps").from(128.1) == std::nullopt);
    CHECK(called("filter", "speed_hz").stored(5) == ControlValue(0.05));
    CHECK(called("filter", "wobble").stored(-40) == ControlValue(-40.0));
    CHECK(called("filter", "follow").stored(-40) == ControlValue(-40.0));
    CHECK(called("filter", "sidechain").stored(16) == ControlValue(16.0)); // The track. 0 is Off.
    CHECK(called("compressor", "ratio").stored(8) == ControlValue(4.0));
    CHECK(called("compressor", "gain").stored(7) == ControlValue(3.5));
    CHECK(called("compressor", "sidechain").stored(16) == ControlValue(16.0)); // The track. 0 is Off.
    CHECK(called("compressor", "bass_cut").stored(120) == ControlValue(120.0)); // In hertz. 0 is Off.
    CHECK(called("compressor", "auto_gain").stored(1) == ControlValue(std::string("on")));
    CHECK(called("pumper", "sidechain").stored(16) == ControlValue(16.0));
    CHECK(called("pumper", "bass_only").stored(200) == ControlValue(200.0)); // In hertz. 0 is Off.
    CHECK(called("eq", "band.1.frequency").stored(400) == ControlValue(400.0));
    CHECK(called("eq", "band.2.gain").stored(-7) == ControlValue(-3.5));
    CHECK(called("eq", "band.5.q").stored(14) == ControlValue(1.4));
    CHECK(called("eq", "band.3.shift").stored(-35) == ControlValue(-35.0));
    CHECK(called("tube_drive", "volume").stored(-9) == ControlValue(-4.5));
    CHECK(called("tube_drive", "clean_bass").stored(150) == ControlValue(150.0)); // In hertz. 0 is Off.
    for (const auto& [mode, word] : std::vector<std::pair<TubeDrive::Mode, std::string>>{
             {TubeDrive::Mode::tube, "tube"}, {TubeDrive::Mode::tape, "tape"},
             {TubeDrive::Mode::transistor, "transistor"}}) {
        CAPTURE(word);
        const auto& driveMode = called("tube_drive", "mode");
        CHECK(driveMode.slides == SlideBy::jump);
        CHECK(driveMode.songVersion == tubeDriveModesVersion);
        CHECK(driveMode.stored(static_cast<int>(mode)) == ControlValue(word));
        CHECK(driveMode.from(ControlValue(word)) == static_cast<int>(mode));
        Effect changed = TubeDrive{};
        driveMode.write(changed, static_cast<int>(mode));
        CHECK(std::get<TubeDrive>(changed).mode == mode);
        CHECK(driveMode.valueIn(changed) == static_cast<int>(mode));
    }
    CHECK(called("pumper", "speed_hz").stored(25) == ControlValue(2.5));
    CHECK(called("tremolo", "speed_hz").stored(47) == ControlValue(4.7));
    CHECK(called("amp", "volume").stored(5) == ControlValue(2.5));
    CHECK(called("amp", "sweet_spot").stored(525) == ControlValue(525.0));
    CHECK(called("distortion", "gain").stored(60) == ControlValue(60.0));
    CHECK(called("distortion", "scoop").stored(-45) == ControlValue(-45.0));
    CHECK(called("distortion", "sweet_spot").stored(525) == ControlValue(525.0));
    CHECK(called("distortion", "volume").stored(-7) == ControlValue(-3.5));
    CHECK(called("distortion", "magic").stored(75) == ControlValue(75.0));
    CHECK(called("chorus", "speed_hz").stored(60) == ControlValue(0.6));
    CHECK(called("chorus", "speed_steps").stored(ChorusSteps{32}.place()) == ControlValue(32.0));
    CHECK(called("chorus", "speed_steps").from(1.0 / 4) == ChorusSteps{1, 4}.place());
    CHECK(called("chorus", "speed_steps").from(32.1) == std::nullopt);
    CHECK(called("chorus", "depth").stored(45) == ControlValue(45.0));
    CHECK(called("chorus", "voices").stored(8) == ControlValue(8.0));
    CHECK(called("chorus", "stereo").stored(75) == ControlValue(75.0));
    CHECK(called("chorus", "clean_bass").stored(150) == ControlValue(150.0));
    CHECK(called("chorus", "warm").stored(1) == ControlValue(std::string("on")));
    CHECK(called("chorus", "mix").stored(100) == ControlValue(100.0));
    CHECK(called("distortion", "ball").stored(0) == ControlValue(std::string("roll")));
    CHECK(called("distortion", "ball").stored(1) == ControlValue(std::string("shoot")));
    CHECK(called("distortion", "ball").from(ControlValue(std::string("shoot"))) == 1);
    CHECK(called("distortion", "sync").stored(1) == ControlValue(std::string("on")));
    CHECK(called("distortion", "speed_steps").stored(DistortionSteps{4}.place()) == ControlValue(4.0));
    CHECK(called("distortion", "speed_hz").stored(25) == ControlValue(2.5));
    CHECK(ringModVersion == 33);
    CHECK(called("ring_mod", "on").songVersion == ringModVersion);
    CHECK(called("ring_mod", "frequency_hz").stored(220) == ControlValue(220.0));
    CHECK(called("ring_mod", "transpose").stored(-12) == ControlValue(-12.0));
    CHECK(called("ring_mod", "wave").stored(67) == ControlValue(67.0));
    for (const auto& [dir, word] : std::vector<std::pair<RingMod::Direction, std::string>>{
             {RingMod::Direction::both, "both"}, {RingMod::Direction::up, "up"}, {RingMod::Direction::down, "down"}}) {
        CAPTURE(word);
        const auto& dirControl = called("ring_mod", "direction");
        CHECK(dirControl.slides == SlideBy::jump);
        CHECK(dirControl.songVersion == ringModVersion);
        CHECK(dirControl.stored(static_cast<int>(dir)) == ControlValue(word));
        CHECK(dirControl.from(ControlValue(word)) == static_cast<int>(dir));
        Effect changed = RingMod{};
        dirControl.write(changed, static_cast<int>(dir));
        CHECK(std::get<RingMod>(changed).direction == dir);
        CHECK(dirControl.valueIn(changed) == static_cast<int>(dir));
    }
    CHECK(called("ring_mod", "wobble").stored(40) == ControlValue(40.0));
    CHECK(called("ring_mod", "sync").stored(1) == ControlValue(std::string("on")));
    CHECK(called("ring_mod", "speed_steps").stored(RingModSteps{32}.place()) == ControlValue(32.0));
    CHECK(called("ring_mod", "speed_steps").from(32.1) == std::nullopt);
    CHECK(called("ring_mod", "speed_hz").stored(5) == ControlValue(0.05));
    CHECK(called("ring_mod", "speed_hz").stored(200) == ControlValue(2.0));
    CHECK(called("ring_mod", "follow_notes").stored(1) == ControlValue(std::string("on")));
    CHECK(called("ring_mod", "mix").stored(50) == ControlValue(50.0));
    for (const auto& [model, word] : std::vector<std::pair<Amp::Model, std::string>>{
             {Amp::Model::britishCrunch, "british_crunch"}, {Amp::Model::acoustic, "acoustic"},
             {Amp::Model::metal, "metal"}, {Amp::Model::bass, "bass"}, {Amp::Model::tinyRadio, "tiny_radio"},
             {Amp::Model::americanClean, "american_clean"}, {Amp::Model::americanTweed, "american_tweed"},
             {Amp::Model::britishChime, "british_chime"}}) {
        CAPTURE(word);
        const auto& ampModel = called("amp", "model");
        CHECK(ampModel.slides == SlideBy::jump);
        CHECK(ampModel.stored(static_cast<int>(model)) == ControlValue(word));
        CHECK(ampModel.from(ControlValue(word)) == static_cast<int>(model));
        Effect changed = Amp{};
        ampModel.write(changed, static_cast<int>(model));
        CHECK(std::get<Amp>(changed).model == model);
        CHECK(ampModel.valueIn(changed) == static_cast<int>(model));
    }
    for (const auto& [box, word] : std::vector<std::pair<Amp::Box, std::string>>{
             {Amp::Box::standard, "standard"}, {Amp::Box::smallBox, "small"}, {Amp::Box::open, "open"},
             {Amp::Box::wall, "wall"}, {Amp::Box::direct, "direct"}}) {
        CAPTURE(word);
        const auto& ampBox = called("amp", "box");
        CHECK(ampBox.slides == SlideBy::jump);
        CHECK(ampBox.songVersion == ampCabMicVersion);
        CHECK(ampBox.stored(static_cast<int>(box)) == ControlValue(word));
        CHECK(ampBox.from(ControlValue(word)) == static_cast<int>(box));
        Effect changed = Amp{};
        ampBox.write(changed, static_cast<int>(box));
        CHECK(std::get<Amp>(changed).box == box);
        CHECK(ampBox.valueIn(changed) == static_cast<int>(box));
    }
    for (const auto& [mic, word] : std::vector<std::pair<Amp::Mic, std::string>>{
             {Amp::Mic::nearCenter, "near_center"}, {Amp::Mic::nearRim, "near_rim"},
             {Amp::Mic::farCenter, "far_center"}, {Amp::Mic::farRim, "far_rim"}}) {
        CAPTURE(word);
        const auto& ampMic = called("amp", "mic");
        CHECK(ampMic.slides == SlideBy::jump);
        CHECK(ampMic.songVersion == ampCabMicVersion);
        CHECK(ampMic.stored(static_cast<int>(mic)) == ControlValue(word));
        CHECK(ampMic.from(ControlValue(word)) == static_cast<int>(mic));
        Effect changed = Amp{};
        ampMic.write(changed, static_cast<int>(mic));
        CHECK(std::get<Amp>(changed).mic == mic);
        CHECK(ampMic.valueIn(changed) == static_cast<int>(mic));
    }
    CHECK(called("fuzz", "volume").stored(7) == ControlValue(3.5));
    CHECK(called("fuzz", "octave").stored(80) == ControlValue(80.0));
    CHECK(called("fuzz", "octave").slides == SlideBy::even);
    CHECK(called("fuzz", "octave").songVersion == fuzzOctaveStarveVersion);
    CHECK(called("fuzz", "starve").stored(75) == ControlValue(75.0));
    CHECK(called("fuzz", "starve").slides == SlideBy::even);
    CHECK(called("fuzz", "starve").songVersion == fuzzOctaveStarveVersion);
    CHECK(called("crusher", "rate_hz").stored(8000) == ControlValue(8000.0));
    CHECK(called("crusher", "volume").stored(-7) == ControlValue(-3.5));
    CHECK(called("crusher", "clean_bass").stored(200) == ControlValue(200.0)); // In hertz. 0 is Off.
    CHECK(called("maximizer", "loudness").stored(13) == ControlValue(6.5));
    CHECK(called("maximizer", "ceiling").stored(-3) == ControlValue(-1.5));
}

TEST_CASE("a note can give each type to each band of an EQ, and the other bands stay as they are")
{
    using Type = EqBand::Type;
    const std::vector<std::pair<Type, std::string>> all{{Type::off, "off"}, {Type::bell, "bell"},
        {Type::lowPass, "low_pass"}, {Type::highPass, "high_pass"}, {Type::bandPass, "band_pass"},
        {Type::lowShelf, "low_shelf"}, {Type::highShelf, "high_shelf"}};
    for (std::size_t band = 0; band < Eq::bandCount; ++band) {
        CAPTURE(band);
        const std::string setting = "band." + std::to_string(band + 1) + ".type";
        const EffectControl& control = effectControls()[findEffectControl("eq", setting).value()];
        CHECK(control.lowest == 0);
        CHECK(control.highest == static_cast<int>(all.size()) - 1);
        for (const auto& [type, word] : all) {
            CAPTURE(word);
            const auto value = control.from(ControlValue(word));
            REQUIRE(value);
            CHECK(control.stored(*value) == ControlValue(word));
            Eq expected;
            expected.bands[band].type = type;
            Effect changed = Eq{};
            control.write(changed, *value);
            CHECK(changed == Effect{expected});
            CHECK(control.valueIn(changed) == *value);
        }
    }
}

TEST_CASE("a note can give each slope to each band of an EQ, whatever type it has")
{
    using Slope = EqBand::Slope;
    const std::vector<std::pair<Slope, std::string>> all{
        {Slope::of12, "12"}, {Slope::of24, "24"}, {Slope::of36, "36"}, {Slope::of48, "48"}};
    for (std::size_t band = 0; band < Eq::bandCount; ++band) {
        CAPTURE(band);
        const std::string setting = "band." + std::to_string(band + 1) + ".slope";
        const EffectControl& control = effectControls()[findEffectControl("eq", setting).value()];
        CHECK(control.words.size() == all.size());
        for (const auto& [slope, word] : all) {
            CAPTURE(word);
            CHECK(std::to_string(decibelsPerOctave(slope)) == word);
            Eq expected;
            expected.bands[band].slope = slope;
            Effect changed = Eq{};
            control.write(changed, control.from(ControlValue(word)).value());
            CHECK(changed == Effect{expected});
            CHECK(control.stored(control.valueIn(changed).value()) == ControlValue(word));
        }
    }
}

TEST_CASE("a note can give Stereo, Middle or Sides to each band of an EQ, and the other bands stay as they are")
{
    using Part = EqBand::Part;
    const std::vector<std::pair<Part, std::string>> all{
        {Part::stereo, "stereo"}, {Part::middle, "middle"}, {Part::sides, "sides"}};
    for (std::size_t band = 0; band < Eq::bandCount; ++band) {
        CAPTURE(band);
        const std::string setting = "band." + std::to_string(band + 1) + ".part";
        const EffectControl& control = effectControls()[findEffectControl("eq", setting).value()];
        CHECK(control.words.size() == all.size());
        CHECK(control.slides == SlideBy::jump);
        for (const auto& [part, word] : all) {
            CAPTURE(word);
            Eq expected;
            expected.bands[band].part = part;
            Effect changed = Eq{};
            control.write(changed, control.from(ControlValue(word)).value());
            CHECK(changed == Effect{expected});
            CHECK(control.stored(control.valueIn(changed).value()) == ControlValue(word));
        }
    }
}

TEST_CASE("a note can set Threshold of each band to Off or -60 to 0 dB, and it can glide")
{
    for (std::size_t band = 0; band < Eq::bandCount; ++band) {
        CAPTURE(band);
        const std::string setting = "band." + std::to_string(band + 1) + ".threshold";
        const EffectControl& control = effectControls()[findEffectControl("eq", setting).value()];
        CHECK(control.canBeOff);
        CHECK(control.slides == SlideBy::even);
        CHECK(control.lowest == eqThresholdOff);
        CHECK(control.highest == EqThreshold::highest);
        CHECK(control.stored(eqThresholdOff) == ControlValue(std::string("off")));
        CHECK(control.from(ControlValue(std::string("off"))) == eqThresholdOff);
        CHECK(control.from(static_cast<double>(eqThresholdOff)) == std::nullopt);
        CHECK(control.stored(-30) == ControlValue(-30.0));
        CHECK(control.from(-30.0) == -30);
        Effect changed = Eq{};
        control.write(changed, -30);
        CHECK(std::get<Eq>(changed).bands[band].threshold == EqThreshold{-30});
        CHECK(control.valueIn(changed) == -30);
        control.write(changed, eqThresholdOff);
        CHECK(std::get<Eq>(changed).bands[band].threshold == std::nullopt);
        CHECK(control.valueIn(changed) == eqThresholdOff);
    }
}

TEST_CASE("only the shelves have a shift")
{
    using Type = EqBand::Type;
    for (const Type type : {Type::lowShelf, Type::highShelf})
        CHECK(hasShift(type));
    for (const Type type : {Type::off, Type::bell, Type::lowPass, Type::highPass, Type::bandPass})
        CHECK_FALSE(hasShift(type));
}

TEST_CASE("only the passes have a slope")
{
    using Type = EqBand::Type;
    for (const Type type : {Type::lowPass, Type::highPass, Type::bandPass})
        CHECK(hasSlope(type));
    for (const Type type : {Type::off, Type::bell, Type::lowShelf, Type::highShelf})
        CHECK_FALSE(hasSlope(type));
}

TEST_CASE("a bell and the shelves have a gain, and no other type has one")
{
    using Type = EqBand::Type;
    for (const Type type : {Type::bell, Type::lowShelf, Type::highShelf})
        CHECK(hasGain(type));
    for (const Type type : {Type::off, Type::lowPass, Type::highPass, Type::bandPass})
        CHECK_FALSE(hasGain(type));
}

TEST_CASE("a note switches Bass only of a pumper off with 0, and no frequency is too low or too high")
{
    const EffectControl& bass = effectControls()[findEffectControl("pumper", "bass_only").value()];
    Effect effect = Pumper{};
    const auto after = [&](int hertz) {
        bass.write(effect, hertz);
        return std::get<Pumper>(effect).bassOnly;
    };
    CHECK(after(200) == PumperBass{200});
    CHECK(bass.valueIn(effect) == 200);
    CHECK(after(0) == std::nullopt);
    CHECK(bass.valueIn(effect) == 0);
    CHECK(after(1) == PumperBass{PumperBass::lowest});
    CHECK(after(501) == PumperBass{PumperBass::highest});
}

TEST_CASE("a note switches Bass cut of a compressor off with 0, and clamps 1..29 to 30 Hz and above 500 to 500 Hz")
{
    const EffectControl& cut = effectControls()[findEffectControl("compressor", "bass_cut").value()];
    Effect effect = Compressor{};
    const auto after = [&](int hertz) {
        cut.write(effect, hertz);
        return std::get<Compressor>(effect).bassCut;
    };
    CHECK(after(120) == CompressorBassCut{120});
    CHECK(cut.valueIn(effect) == 120);
    CHECK(after(0) == std::nullopt);
    CHECK(cut.valueIn(effect) == 0);
    CHECK(after(1) == CompressorBassCut{CompressorBassCut::lowest});
    CHECK(after(501) == CompressorBassCut{CompressorBassCut::highest});
}

TEST_CASE("a note switches Clean bass of a crusher off with 0, and no frequency is too low or too high")
{
    const EffectControl& bass = effectControls()[findEffectControl("crusher", "clean_bass").value()];
    Effect effect = Crusher{};
    const auto after = [&](int hertz) {
        bass.write(effect, hertz);
        return std::get<Crusher>(effect).cleanBass;
    };
    CHECK(after(200) == CrusherBass{200});
    CHECK(bass.valueIn(effect) == 200);
    CHECK(after(0) == std::nullopt);
    CHECK(bass.valueIn(effect) == 0);
    CHECK(after(1) == CrusherBass{CrusherBass::lowest});
    CHECK(after(501) == CrusherBass{CrusherBass::highest});
}

TEST_CASE("a note switches Clean bass of a tube drive off with 0, glides in octaves, and clamps to 60..500 Hz")
{
    const EffectControl& bass = effectControls()[findEffectControl("tube_drive", "clean_bass").value()];
    CHECK(bass.slides == SlideBy::octaves);
    CHECK(bass.lowestActive == TubeDriveBass::lowest);
    CHECK(bass.songVersion == tubeDriveModesVersion);
    Effect effect = TubeDrive{};
    const auto after = [&](int hertz) {
        bass.write(effect, hertz);
        return std::get<TubeDrive>(effect).cleanBass;
    };
    CHECK(after(150) == TubeDriveBass{150});
    CHECK(bass.valueIn(effect) == 150);
    CHECK(after(0) == std::nullopt);
    CHECK(bass.valueIn(effect) == 0);
    CHECK(after(1) == TubeDriveBass{TubeDriveBass::lowest});
    CHECK(after(501) == TubeDriveBass{TubeDriveBass::highest});
}

TEST_CASE(
    "echo times, steps, a Sidechain, Bass only and Clean bass of a crusher change on the step, and frequencies, speeds and a Q in octaves")
{
    for (const EffectControl& control : effectControls()) {
        CAPTURE(control.kind);
        CAPTURE(control.setting);
        const std::set<std::string_view> onTheStep{
            "left", "right", "gap_ms", "gap_steps", "speed_steps", "sidechain", "bass_only"};
        const bool isOnTheStep =
            onTheStep.contains(control.setting)
            || (control.kind == "stutter" && (control.setting == "length" || control.setting == "every"))
            || (control.kind == "crusher" && control.setting == "clean_bass");
        const bool isFrequency = control.setting == "cutoff" || control.setting.ends_with("_cut")
            || control.setting.ends_with(".frequency") || control.setting == "frequency_hz"
            || control.setting == "rate_hz" || control.setting == "sweet_spot"
            || ((control.kind == "tube_drive" || control.kind == "chorus") && control.setting == "clean_bass");
        const bool isSpeed = std::set<std::string_view>{"speed_hz", "attack_ms", "hold_ms", "release_ms", "delay_ms"}.contains(
            control.setting);
        const bool isWidth = control.setting.ends_with(".q");
        CHECK((control.slides == SlideBy::jump) == (isOnTheStep || !control.words.empty()));
        CHECK((control.slides == SlideBy::octaves) == (isFrequency || isSpeed || isWidth));
        CHECK((control.slides != SlideBy::octaves || control.lowest > 0 || control.lowestActive > 0));
    }
}

TEST_CASE("row Mix exists for all strip and Master effects except Delay, Reverb and Maximizer, and presets keep it")
{
    CHECK(effectMixVersion == 31);
    for (const std::string_view kind :
        {"filter", "eq", "tube_drive", "pumper", "gate", "tremolo", "amp", "fuzz", "crusher", "distortion"}) {
        CAPTURE(kind);
        const auto index = findEffectControl(kind, "mix");
        REQUIRE(index.has_value());
        const EffectControl& control = effectControls()[*index];
        CHECK(control.lowest == 0);
        CHECK(control.highest == 100);
        CHECK(control.slides == SlideBy::even);
        CHECK(control.songVersion == effectMixVersion);
    }
    CHECK_FALSE(findEffectControl("delay", "mix").has_value());
    CHECK_FALSE(findEffectControl("reverb", "mix").has_value());
    CHECK_FALSE(findEffectControl("maximizer", "mix").has_value());
    REQUIRE(findEffectControl("compressor", "mix").has_value());
    REQUIRE(findEffectControl("ring_mod", "mix").has_value());
    REQUIRE(findEffectControl("chorus", "mix").has_value());

    CHECK_FALSE(hasRowMix(NoEffect{}));
    CHECK_FALSE(hasRowMix(Delay{}));
    CHECK_FALSE(hasRowMix(Reverb{}));
    CHECK_FALSE(hasRowMix(Maximizer{}));
    CHECK(hasRowMix(Compressor{}));
    CHECK(hasRowMix(Chorus{}));
    CHECK(rowMixOf(Compressor{.mix = CompressorMix{45}}) == 45);
    CHECK(hasRowMix(RingMod{}));
    CHECK(rowMixOf(RingMod{}) == 50);
    CHECK(rowMixOf(RingMod{.mix = RingModMix{35}}) == 35);
    const Effect ringModEffect{RingMod{}};
    CHECK(stripMixOf(ringModEffect) == nullptr);
    CHECK(rowMixOf(Chorus{.mix = ChorusMix{75}}) == 75);
    CHECK(rowMixOf(Delay{}) == std::nullopt);
    CHECK(rowMixOf(Reverb{}) == std::nullopt);
    CHECK(rowMixOf(Maximizer{}) == std::nullopt);

    const std::array<Effect, 10> mixable{TrackFilter{.mix = EffectMix{40}}, Eq{.mix = EffectMix{40}},
        TubeDrive{.mix = EffectMix{40}}, Pumper{.mix = EffectMix{40}}, Gate{.mix = EffectMix{40}},
        Tremolo{.mix = EffectMix{40}}, Amp{.mix = EffectMix{40}}, Fuzz{.mix = EffectMix{40}},
        Crusher{.mix = EffectMix{40}}, Distortion{.mix = EffectMix{40}}};
    for (const Effect& effect : mixable) {
        CAPTURE(effect.index());
        CHECK(hasRowMix(effect));
        CHECK(rowMixOf(effect) == 40);
        const Effect preset = settingsOfPreset(effect);
        CHECK(rowMixOf(preset) == 100);
    }
    // Compressor, RingMod and Chorus presets own their own pedal Mix slider (no second strip blend).
    CHECK(rowMixOf(settingsOfPreset(Compressor{.mix = CompressorMix{45}})) == 45);
    CHECK(rowMixOf(settingsOfPreset(RingMod{.mix = RingModMix{35}, .isOn = false})) == 35);
    CHECK(std::get<RingMod>(settingsOfPreset(RingMod{.mix = RingModMix{35}, .isOn = false})).isOn);
    CHECK(rowMixOf(settingsOfPreset(Chorus{.mix = ChorusMix{100}})) == 100);
    CHECK(hasRowMix(Flanger{}));
    CHECK(rowMixOf(Flanger{.mix = FlangerMix{35}}) == 35);
    const Effect flangerEffect{Flanger{}};
    CHECK(stripMixOf(flangerEffect) == nullptr);
    CHECK(rowMixOf(settingsOfPreset(Flanger{.mix = FlangerMix{35}})) == 35);
}

TEST_CASE("flanger controls match locked ranges, defaults, glide rules, and v33 song format")
{
    CHECK(flangerVersion == 33);
    const Flanger usual{};
    CHECK_FALSE(usual.sync);
    CHECK(usual.speed == FlangerSpeed{35});
    CHECK(usual.depth == FlangerDepth{60});
    CHECK(usual.delay == FlangerDelay{15});
    CHECK(usual.feedback == FlangerFeedback{50});
    CHECK(usual.stereo == FlangerStereo{50});
    CHECK(usual.mix == FlangerMix{50});
    CHECK_FALSE(usual.throughZero);
    CHECK(usual.isOn);

    const auto called = [](std::string_view setting) -> const EffectControl& {
        const auto index = findEffectControl("flanger", setting);
        REQUIRE(index.has_value());
        return effectControls()[*index];
    };
    for (const std::string_view setting :
        {"on", "speed_steps", "speed_hz", "sync", "depth", "delay_ms", "feedback", "stereo", "mix", "through_zero"})
        CHECK(called(setting).songVersion == flangerVersion);

    CHECK(called("speed_hz").slides == SlideBy::octaves);
    CHECK(called("speed_hz").partsInOne == 100);
    CHECK(called("speed_hz").stored(35) == ControlValue(0.35));
    CHECK(called("speed_hz").from(0.05) == 5);
    CHECK(called("speed_hz").from(10.0) == 1000);
    CHECK(called("speed_steps").slides == SlideBy::jump);
    CHECK(called("speed_steps").isStepLength);
    CHECK(called("speed_steps").stored(FlangerSteps{1, 4}.place()) == ControlValue(0.25));
    CHECK(called("speed_steps").stored(FlangerSteps{64}.place()) == ControlValue(64.0));
    CHECK(called("speed_steps").from(128.0) == std::nullopt);
    CHECK(called("depth").slides == SlideBy::even);
    CHECK(called("delay_ms").slides == SlideBy::octaves);
    CHECK(called("delay_ms").partsInOne == 10);
    CHECK(called("delay_ms").stored(15) == ControlValue(1.5));
    CHECK(called("delay_ms").from(0.2) == 2);
    CHECK(called("delay_ms").from(10.0) == 100);
    CHECK(called("feedback").slides == SlideBy::even);
    CHECK(called("feedback").lowest == -95);
    CHECK(called("feedback").highest == 95);
    CHECK(called("stereo").slides == SlideBy::even);
    CHECK(called("mix").slides == SlideBy::even);
    CHECK(called("sync").slides == SlideBy::jump);
    CHECK(called("through_zero").slides == SlideBy::jump);
}

TEST_CASE("tremolo Steps is an on/off automation control at v31 while step levels and pattern length are not automated")
{
    CHECK(tremoloStepsVersion == 31);
    const auto index = findEffectControl("tremolo", "steps");
    REQUIRE(index.has_value());
    const EffectControl& control = effectControls()[*index];
    CHECK(control.lowest == 0);
    CHECK(control.highest == 1);
    CHECK(control.slides == SlideBy::jump);
    CHECK(control.songVersion == tremoloStepsVersion);
    CHECK(control.stored(0) == ControlValue(std::string("off")));
    CHECK(control.stored(1) == ControlValue(std::string("on")));
    CHECK(control.from(ControlValue(std::string("off"))) == 0);
    CHECK(control.from(ControlValue(std::string("on"))) == 1);

    CHECK_FALSE(findEffectControl("tremolo", "pattern_length").has_value());
    CHECK_FALSE(findEffectControl("tremolo", "step_levels").has_value());
    CHECK_FALSE(findEffectControl("tremolo", "step.1").has_value());

    Tremolo custom{};
    CHECK_FALSE(hasStepRhythm(custom));
    CHECK(custom.patternLength == TremoloPatternLength::of16);
    CHECK(custom.stepLevels == defaultTremoloStepLevels);

    custom.useSteps = true;
    custom.patternLength = TremoloPatternLength::of12;
    custom.stepLevels[0] = TremoloStepLevel{25};
    custom.stepLevels[15] = TremoloStepLevel{90};
    custom.mix = EffectMix{40};
    custom.isOn = false;
    CHECK(hasStepRhythm(custom));

    const Effect preset = settingsOfPreset(custom);
    const auto& presetTremolo = std::get<Tremolo>(preset);
    CHECK(presetTremolo.isOn);
    CHECK(presetTremolo.mix == EffectMix{100});
    CHECK(presetTremolo.useSteps);
    CHECK(presetTremolo.patternLength == TremoloPatternLength::of12);
    CHECK(presetTremolo.stepLevels == custom.stepLevels);
}

TEST_CASE("pumper custom curve is validated, evaluated, kept in presets, and stays out of automation controls")
{
    CHECK(pumperCurveVersion == 32);
    CHECK_FALSE(findEffectControl("pumper", "custom_curve").has_value());
    CHECK_FALSE(findEffectControl("pumper", "curve").has_value());

    const PumperCurve smooth = smoothPumperCurve();
    const PumperCurve tight = tightPumperCurve();
    const PumperCurve doubled = doublePumperCurve();
    CHECK(smooth.isValid());
    CHECK(tight.isValid());
    CHECK(doubled.isValid());
    CHECK(doubled.count == 6);
    CHECK(evaluatePumperCurve(doubled, 0.0) == doctest::Approx(0.08));
    CHECK(evaluatePumperCurve(doubled, 0.36) == doctest::Approx(0.86));
    CHECK(evaluatePumperCurve(doubled, 0.56) == doctest::Approx(0.35));
    CHECK(evaluatePumperCurve(doubled, 1.0) == doctest::Approx(0.96));
    // Linear midpoint between (36, 86) and (56, 35) is at x = 46 -> y = 60.5%.
    CHECK(evaluatePumperCurve(doubled, 0.46) == doctest::Approx(0.605));

    PumperCurve invalid{};
    CHECK_FALSE(invalid.isValid()); // 0 points.
    invalid.count = 1;
    CHECK_FALSE(invalid.isValid()); // Fewer than 2 points.
    invalid = makePumperCurve({{PumperCurveX{0}, PumperCurveY{10}}, {PumperCurveX{100}, PumperCurveY{90}}});
    CHECK(invalid.isValid());
    invalid.points[0].x = PumperCurveX{80};
    invalid.points[1].x = PumperCurveX{20};
    CHECK_FALSE(invalid.isValid()); // Unsorted.

    Pumper custom{.sidechain = Sidechain{3}, .isOn = false, .mix = EffectMix{40}, .customCurve = doubled};
    const Effect preset = settingsOfPreset(custom);
    const auto& presetPumper = std::get<Pumper>(preset);
    CHECK(presetPumper.isOn);
    CHECK(presetPumper.sidechain == Sidechain{0});
    CHECK(presetPumper.mix == EffectMix{100});
    CHECK(presetPumper.customCurve == doubled);
}

TEST_CASE("Tiny speaker switches Speaker on the step and glides the five continuous sliders")
{
    for (const std::string_view setting : {"speaker", "size", "dirt", "battery", "noise", "volume"}) {
        CAPTURE(setting);
        const auto index = findEffectControl("tiny_speaker", setting);
        REQUIRE(index);
        const auto& control = effectControls()[*index];
        CHECK(control.slides == (setting == "speaker" ? SlideBy::jump : SlideBy::even));
    }
}
