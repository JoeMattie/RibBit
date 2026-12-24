#include "synth/instruments/Chords.h"
#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Presets.h"

#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <ostream>
#include <set>

using namespace iconsequence;

TEST_CASE("every control has its own id and a default inside its range")
{
    std::set<std::string_view> ids;
    for (const ControlInfo& info : controlTable()) {
        CAPTURE(info.id);
        CHECK(ids.insert(info.id).second);
        CHECK(info.lowest < info.highest);
        CHECK(info.defaultValue >= info.lowest);
        CHECK(info.defaultValue <= info.highest);
        CHECK(findControl(info.id) == info.control);
    }
}

TEST_CASE("an instrument's settings are made safe for the sound thread")
{
    const InstrumentSound sound({
        .name = "Test",
        .isDrum = false,
        .controls = {{"volume", 900.0}, {"waveform", "sine"}, {"from_the_future", 3.0}},
    });
    CHECK(sound[Control::volume] == 2.0f);
    CHECK(sound[Control::waveform] == 0.0f);
    CHECK(sound[Control::pan] == 0.0f);
}

TEST_CASE("a setting of a kind that the control does not have gets its default")
{
    const InstrumentSound sound(
        {.name = "Newer", .isDrum = false, .controls = {{"volume", "loud"}, {"pan", UnknownValue{"[1, 2]"}}, {"waveform", "drawn"}, {"chord", 2.0}}});
    CHECK(sound[Control::volume] == 1.0f);
    CHECK(sound[Control::pan] == 0.0f);
    CHECK(sound.choice<Waveform>(Control::waveform) == Waveform::square);
    CHECK(sound.choice<Chord>(Control::chord) == Chord::off);
}

TEST_CASE("a setting that is not a number gets its default")
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinite = std::numeric_limits<double>::infinity();
    const InstrumentSound sound({.name = "Bad", .isDrum = false, .controls = {{"volume", nan}, {"pan", infinite}}});
    CHECK(sound[Control::volume] == 1.0f);
    CHECK(sound[Control::pan] == 0.0f);
}

TEST_CASE("a knob covers the whole range and finds its way back")
{
    for (const ControlInfo& info : controlTable()) {
        CAPTURE(info.id);
        CHECK(valueAt(info, 0) == doctest::Approx(info.lowest));
        CHECK(valueAt(info, 1) == doctest::Approx(info.highest));
        CHECK(valueAt(info, positionOf(info, info.defaultValue)) == doctest::Approx(info.defaultValue));
    }
    CHECK(valueAt(controlInfo(Control::attack), 0.5) == doctest::Approx(std::sqrt(5000.0)));
    CHECK(valueAt(controlInfo(Control::volume), 0.5) == doctest::Approx(0.5));
}

TEST_CASE("every choice of a list has its own id")
{
    for (const ControlInfo& info : controlTable()) {
        CAPTURE(info.id);
        CHECK((info.scale == ControlScale::choice) == !info.choices.empty());
        std::set<std::string_view> ids;
        for (const ControlChoice& choice : info.choices)
            CHECK(ids.insert(choice.id).second);
        if (!info.choices.empty())
            CHECK(info.highest == static_cast<double>(info.choices.size() - 1));
    }
}

TEST_CASE("a value is stored in the way that it is read")
{
    for (const ControlInfo& info : controlTable()) {
        CAPTURE(info.id);
        for (const double position : {0.0, 0.3, 0.5, 1.0}) {
            const double value = valueAt(info, position);
            CHECK(valueFrom(info, toStore(info, value)) == value);
        }
    }
    CHECK(toStore(controlInfo(Control::waveform), 5) == ControlValue("square"));
    CHECK(toStore(controlInfo(Control::tune), -11.8) == ControlValue(-12.0));
    CHECK_FALSE(valueFrom(controlInfo(Control::tune), "square").has_value());
}

TEST_CASE("the table says what the screen needs to know")
{
    std::string_view group;
    std::set<std::string_view> finished;
    for (const ControlInfo& info : controlTable()) {
        CAPTURE(info.id);
        CHECK_FALSE(info.name.empty());
        CHECK(info.explanation.ends_with("."));
        if (info.group != group)
            CHECK(finished.insert(info.group).second); // The controls of a group are neighbours.
        group = info.group;
        if (info.shownWhen)
            CHECK(controlInfo(info.shownWhen->control).highest >= info.shownWhen->value);
    }
}

TEST_CASE("every preset uses only settings that the table knows, in range")
{
    std::set<std::string> names;
    for (const Preset& preset : builtInPresets()) {
        CAPTURE(preset.sound.name);
        CHECK(names.insert(preset.sound.name).second);
        CHECK_FALSE(preset.purpose.empty());
        for (const auto& [id, stored] : preset.sound.controls) {
            CAPTURE(id);
            const auto control = findControl(id);
            REQUIRE(control.has_value());
            const auto value = valueFrom(controlInfo(*control), stored);
            REQUIRE(value.has_value());
            CHECK(toStore(controlInfo(*control), *value) == stored);
        }
    }
    CHECK(builtInPresets().size() == 21);
    CHECK(builtInPresets().front().sound.controls.empty());
}
