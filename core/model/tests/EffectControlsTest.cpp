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

const std::array<Effect, 14> kinds{NoEffect{}, Delay{}, Reverb{}, TrackFilter{}, Eq{}, Compressor{}, TubeDrive{},
    Pumper{}, Gate{}, Tremolo{}, Amp{}, Fuzz{}, Crusher{}, Maximizer{}};

} // namespace

TEST_CASE("each setting is read from its own kind of effect and written there, and leaves every other effect alone")
{
    for (const EffectControl& control : effectControls()) {
        CAPTURE(control.kind);
        CAPTURE(control.setting);
        int found = 0;
        for (const Effect& usual : kinds) {
            const auto before = control.valueIn(usual);
            const int another = before == control.lowest + 1 ? control.lowest : control.lowest + 1;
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
        const bool isSwitch = std::set<std::string_view>{"on", "gap_sync", "sync"}.contains(control.setting);
        CHECK(control.from(on).has_value() == isSwitch);
        CHECK(control.from(band).has_value() == (control.setting == "type"));
        for (const int value : {control.lowest - 1, control.highest + 1})
            CHECK(control.from(static_cast<double>(value) / control.partsInOne) == std::nullopt);
        const double highest = control.isStepLength ? 16.0 : static_cast<double>(control.highest) / control.partsInOne;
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
    CHECK(called("compressor", "ratio").stored(8) == ControlValue(4.0));
    CHECK(called("compressor", "gain").stored(7) == ControlValue(3.5));
    CHECK(called("eq", "band.1.frequency").stored(400) == ControlValue(400.0));
    CHECK(called("eq", "band.2.gain").stored(-7) == ControlValue(-3.5));
    CHECK(called("eq", "band.5.q").stored(14) == ControlValue(1.4));
    CHECK(called("eq", "band.3.shift").stored(-35) == ControlValue(-35.0));
    CHECK(called("tube_drive", "volume").stored(-9) == ControlValue(-4.5));
    CHECK(called("pumper", "speed_hz").stored(25) == ControlValue(2.5));
    CHECK(called("tremolo", "speed_hz").stored(47) == ControlValue(4.7));
    CHECK(called("amp", "volume").stored(5) == ControlValue(2.5));
    CHECK(called("fuzz", "volume").stored(7) == ControlValue(3.5));
    CHECK(called("crusher", "rate_hz").stored(8000) == ControlValue(8000.0));
    CHECK(called("crusher", "volume").stored(-7) == ControlValue(-3.5));
    CHECK(called("crusher", "clean_bass").stored(60) == ControlValue(60.0));
    CHECK(called("maximizer", "loudness").stored(13) == ControlValue(6.5));
    CHECK(called("maximizer", "ceiling").stored(-3) == ControlValue(-1.5));
}

TEST_CASE("a note can turn Clean bass of a crusher off, and has a word for that")
{
    const EffectControl& control = effectControls()[findEffectControl("crusher", "clean_bass").value()];
    const Effect with = Crusher{.cleanBass = CrusherBass{60}}, without = Crusher{};
    Effect changed = with;
    control.write(changed, control.from(std::string("off")).value());
    CHECK(changed == without);
    CHECK(control.stored(control.valueIn(without).value()) == ControlValue(std::string("off")));
    control.write(changed, control.from(60.0).value());
    CHECK(changed == with);
    CHECK(control.stored(control.valueIn(with).value()) == ControlValue(60.0));
    CHECK(control.from(59.0) == std::nullopt); // No frequency says Off.
    CHECK(control.from(std::string("on")) == std::nullopt);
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

TEST_CASE("times of echoes and whole steps change on the step, and frequencies, speeds and a Q slide in octaves")
{
    for (const EffectControl& control : effectControls()) {
        CAPTURE(control.setting);
        const bool isTime = std::set<std::string_view>{"left", "right", "gap_ms", "gap_steps", "speed_steps"}.contains(
            control.setting);
        const bool isFrequency = control.setting == "cutoff" || control.setting.ends_with("_cut")
            || control.setting.ends_with(".frequency") || control.setting == "rate_hz"
            || control.setting == "clean_bass";
        const bool isSpeed = std::set<std::string_view>{"speed_hz", "attack_ms", "hold_ms", "release_ms"}.contains(
            control.setting);
        const bool isWidth = control.setting.ends_with(".q");
        CHECK((control.slides == SlideBy::jump) == (isTime || !control.words.empty()));
        CHECK((control.slides == SlideBy::octaves) == (isFrequency || isSpeed || isWidth));
        CHECK((control.slides != SlideBy::octaves || control.lowest > 0)); // There is no octave above 0.
    }
}
