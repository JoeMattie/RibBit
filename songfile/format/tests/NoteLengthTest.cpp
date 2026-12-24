#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <map>
#include <string>

using namespace iconsequence;

namespace {

using Settings = std::map<std::string, ControlValue>;

Instrument soundWith(Settings settings)
{
    return {.name = "Air", .controls = std::move(settings)};
}

/// The three settings after saving and opening the sound.
Settings afterSaving(const Instrument& sound)
{
    const auto text = soundToText(sound, test::synthRules());
    REQUIRE(text.ok());
    const auto opened = soundFromText(text.value(), test::synthRules());
    REQUIRE(opened.ok());
    CHECK_FALSE(opened.value().report.keepOriginal());
    CHECK(opened.value().report.repairs.empty());
    const Settings& all = opened.value().sound.controls;
    return {{"ms", all.at("length_ms")}, {"steps", all.at("length_steps")}, {"sync", all.at("length_sync")}};
}

/// A sound file with only these settings.
Settings opened(const std::string& settings, bool isRepaired)
{
    const std::string text =
        R"({"format":"iconsequence-sound","formatVersion":1,"oldestReader":1,"savedBy":"test","sound":{"name":"Air",)"
        R"("drum":false,"synthVersion":1,"settings":{)" +
        settings + "}}}";
    const auto sound = soundFromText(text, test::synthRules());
    REQUIRE(sound.ok());
    CHECK(sound.value().report.repairs.empty() == !isRepaired);
    const Settings& all = sound.value().sound.controls;
    return {{"ms", all.at("length_ms")}, {"steps", all.at("length_steps")}, {"sync", all.at("length_sync")}};
}

const Settings allOff{{"ms", "off"}, {"steps", "off"}, {"sync", "off"}};

} // namespace

TEST_CASE("a sound with a length in milliseconds keeps it")
{
    CHECK(afterSaving(soundWith({{"length_ms", 250.0}})) == Settings{{"ms", 250.0}, {"steps", "off"}, {"sync", "off"}});
}

TEST_CASE("a sound with a length in steps keeps it")
{
    CHECK(afterSaving(soundWith({{"length_steps", "0.3_steps"}, {"length_sync", "on"}})) ==
          Settings{{"ms", "off"}, {"steps", "0.3_steps"}, {"sync", "on"}});
}

TEST_CASE("a sound with both lengths keeps both when its switch changes")
{
    Instrument sound = soundWith({{"length_ms", 1500.0}, {"length_steps", "12_steps"}, {"length_sync", "on"}});
    CHECK(afterSaving(sound) == Settings{{"ms", 1500.0}, {"steps", "12_steps"}, {"sync", "on"}});
    sound.controls["length_sync"] = "off";
    CHECK(afterSaving(sound) == Settings{{"ms", 1500.0}, {"steps", "12_steps"}, {"sync", "off"}});
}

TEST_CASE("a sound whose lengths are off keeps them off, whatever the switch says")
{
    CHECK(afterSaving(soundWith({{"length_ms", "off"}, {"length_steps", "off"}, {"length_sync", "off"}})) == allOff);
    CHECK(afterSaving(soundWith({{"length_ms", "off"}, {"length_steps", "off"}, {"length_sync", "on"}})) ==
          Settings{{"ms", "off"}, {"steps", "off"}, {"sync", "on"}});
}

TEST_CASE("a sound file without the three settings for the length has them off, and that is no repair")
{
    CHECK(opened("", false) == allOff);
}

TEST_CASE("a length out of its range gets the nearest one, and one of the wrong kind is off")
{
    CHECK(opened(R"("length_ms":3)", true).at("ms") == ControlValue(10.0));
    CHECK(opened(R"("length_ms":20000)", true).at("ms") == ControlValue(10'000.0));
    CHECK(opened(R"("length_ms":"long")", true).at("ms") == ControlValue("off"));
    CHECK(opened(R"("length_steps":4)", true).at("steps") == ControlValue("off"));
}
