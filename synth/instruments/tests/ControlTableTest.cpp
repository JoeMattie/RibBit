#include "synth/instruments/Chords.h"
#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Presets.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <ostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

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
        {.name = "Newer", .isDrum = false, .controls = {{"volume", "loud"}, {"pan", UnknownValue{"[1, 2]"}}, {"waveform", "painted"}, {"chord", 2.0}}});
    CHECK(sound[Control::volume] == 1.0f);
    CHECK(sound[Control::pan] == 0.0f);
    CHECK(sound.choice<Waveform>(Control::waveform) == Waveform::pulse);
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

TEST_CASE("the knob for Width stops at 50, 25, 12.5 and 6.25% and at whole percents, and others can be typed")
{
    const ControlInfo& width = controlInfo(Control::width);
    CHECK(width.stops.size() == 48);
    CHECK(std::ranges::is_sorted(width.stops));
    for (const double wanted : {50.0, 25.0, 12.5, 6.25, 5.0, 6.0, 7.0, 13.0, 49.0})
        CHECK(std::ranges::count(width.stops, wanted) == 1);
    const auto last = static_cast<double>(width.stops.size() - 1);
    for (std::size_t stop = 0; stop < width.stops.size(); ++stop) {
        const double position = static_cast<double>(stop) / last;
        CHECK(positionOf(width, width.stops[stop]) == doctest::Approx(position));
        for (const double beside : {-0.4, 0.0, 0.4})
            CHECK(valueAt(width, position + beside / last) == width.stops[stop]);
    }

    CHECK(valueFrom(width, 37.4) == 37.4);
    CHECK(positionOf(width, 37.4) > positionOf(width, 37));
    CHECK(positionOf(width, 37.4) < positionOf(width, 38));
    CHECK(valueFrom(width, 2.0) == 5);
    CHECK(valueFrom(width, 80.0) == 50);
}

TEST_CASE("a sound plays its wave as wide as Width says, and Hiss and Clap have no width")
{
    const auto sound = [](const std::string& wave, double width) {
        return InstrumentSound({.name = "Test", .controls = {{"waveform", wave}, {"width", width}}});
    };
    CHECK(InstrumentSound().source() == pulseOf(50));
    CHECK(sound("pulse", 12.5).source() == pulseOf(12.5));
    CHECK(sound("pulse", 30).source() == pulseOf(30));
    for (std::size_t index = 0; index < static_cast<std::size_t>(Waveform::drawn); ++index) {
        const auto waveform = static_cast<Waveform>(index);
        const std::string id{controlInfo(Control::waveform).choices[index].id};
        CAPTURE(id);
        const bool hasCycle = waveform != Waveform::hiss && waveform != Waveform::clap;
        CHECK(hasWidth(waveform) == hasCycle);
        CHECK((sound(id, 30).source() != sound(id, 50).source()) == hasCycle);
        CHECK(sound(id, 30).source() == sound(id, 30).source());
        CHECK(sound(id, 50).source().table == (waveOf(waveform).table ? &*waveOf(waveform).table : nullptr));
        CHECK(sound(id, 50).heldTable() == nullptr);
    }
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
    CHECK(toStore(controlInfo(Control::waveform), 5) == ControlValue("pulse"));
    CHECK(toStore(controlInfo(Control::tune), -11.8) == ControlValue(-12.0));
    CHECK_FALSE(valueFrom(controlInfo(Control::tune), "square").has_value());
}

TEST_CASE("a note's length can be saved in ms and in steps, and every built-in sound has it off")
{
    const ControlInfo& ms = controlInfo(Control::lengthMs);
    CHECK(toStore(ms, 250) == ControlValue(250.0));
    CHECK(valueFrom(ms, 250.0) == 250);
    CHECK(toStore(ms, ms.highest) == ControlValue("off"));
    CHECK(valueFrom(ms, "off") == ms.highest);
    CHECK_FALSE(valueFrom(ms, "long").has_value());
    CHECK_FALSE(valueFrom(controlInfo(Control::release), "off").has_value());

    const ControlInfo& steps = controlInfo(Control::lengthSteps);
    std::vector<double> amounts;
    for (const ControlChoice& choice : steps.choices)
        amounts.push_back(choice.amount);
    CHECK(amounts == std::vector<double>{0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1, 1.1, 1.2, 1.3, 1.4,
                                         1.5, 1.6, 1.7, 1.8, 1.9, 2, 3, 4, 6, 8, 12, 16, 32, 0});
    CHECK(toStore(steps, 4) == ControlValue("0.5_steps"));

    for (const Preset& preset : builtInPresets()) {
        CAPTURE(preset.sound.name);
        const InstrumentSound sound(preset.sound);
        CHECK(toStore(controlInfo(Control::lengthSync), sound[Control::lengthSync]) == ControlValue("off"));
        CHECK(toStore(ms, sound[Control::lengthMs]) == ControlValue("off"));
        CHECK(toStore(steps, sound[Control::lengthSteps]) == ControlValue("off"));
    }
}

TEST_CASE("a length of 10 seconds is not Off, which comes after it at the end of the knob")
{
    const ControlInfo& ms = controlInfo(Control::lengthMs);
    CHECK(isOff(ms, valueAt(ms, 1)));
    CHECK_FALSE(isOff(ms, valueAt(ms, 0.99)));
    CHECK(valueFrom(ms, 10000.0) == 10000);
    CHECK_FALSE(isOff(ms, 10000));
    CHECK(toStore(ms, 10000) == ControlValue(10000.0));
    CHECK(valueFrom(ms, 20000.0) == 10000); // A number is never Off.
    CHECK(toStore(ms, 10000.1) == ControlValue("off"));
    CHECK(valueFrom(ms, toStore(ms, 10000.1)) == ms.highest);
    CHECK_FALSE(isOff(controlInfo(Control::release), 10000));
}

TEST_CASE("a pitch of the arpeggiator goes from -24 to 24, and Off comes before that at the start of the knob")
{
    for (const Control control :
        {Control::arpeggio1, Control::arpeggio2, Control::arpeggio3, Control::arpeggio4, Control::arpeggio5}) {
        const ControlInfo& pitch = controlInfo(control);
        CAPTURE(pitch.id);
        CHECK(isOff(pitch, valueAt(pitch, 0)));
        CHECK(valueAt(pitch, 1.0 / 49) == -24);
        CHECK_FALSE(isOff(pitch, -24));
        CHECK(toStore(pitch, -24) == ControlValue(-24.0));
        CHECK(toStore(pitch, valueAt(pitch, 0)) == ControlValue("off"));
        CHECK(positionOf(pitch, *valueFrom(pitch, "off")) == 0);
        CHECK(valueFrom(pitch, -30.0) == -24); // A number is never Off.
        CHECK(valueFrom(pitch, 30.0) == 24);
        CHECK(lowestNumber(pitch) == -24);
        CHECK(highestNumber(pitch) == 24);
        CHECK(isOff(pitch, pitch.defaultValue) == (control != Control::arpeggio1)); // So one key plays one pitch.
        CHECK(pitch.hidden == (control == Control::arpeggio1));
    }
    // The first of the five in the files is the note itself, and that has no box.
    CHECK(controlInfo(Control::arpeggio1).defaultValue == 0);
    CHECK(controlInfo(Control::arpeggio2).name == "Pitch 1");
    CHECK(controlInfo(Control::arpeggio5).name == "Pitch 4");
    CHECK(canBeOff(controlInfo(Control::lengthMs)));
    CHECK_FALSE(canBeOff(controlInfo(Control::tune)));
}

TEST_CASE("the text of a speed of the arpeggiator is the length of each pitch, where a step is 1/16")
{
    for (const ControlChoice& speed : controlInfo(Control::arpeggioSpeed).choices) {
        CAPTURE(speed.id);
        CAPTURE(speed.name);
        if (speed.id == "all_at_once") {
            CHECK(speed.name == "All at once");
            CHECK(speed.amount == 0);
            continue;
        }
        std::string words(speed.id); // Such as 3_per_8_steps, or 4_per_step.
        std::ranges::replace(words, '_', ' ');
        std::istringstream inFile(words);
        std::istringstream onScreen{std::string(speed.name)};
        std::string per;
        char slash = ' ';
        int pitches = 0, steps = 0, upper = 0, lower = 0;
        REQUIRE((inFile >> pitches >> per));
        if (!(inFile >> steps))
            steps = 1;
        REQUIRE((onScreen >> upper >> slash >> lower));
        CHECK(slash == '/');
        CHECK(upper * 16 * pitches == lower * steps);
        CHECK(std::gcd(upper, lower) == 1);
        CHECK(speed.amount == static_cast<double>(pitches) / steps);
    }
}

TEST_CASE("the speeds of the arpeggiator go from slow to fast, and those that came later are marked")
{
    std::string laterOnes;
    double before = 0;
    for (const ControlChoice& speed : controlInfo(Control::arpeggioSpeed).choices) {
        CAPTURE(speed.id);
        laterOnes += speed.cameLater ? std::string(speed.id) + ' ' : "";
        CHECK((speed.amount > before || speed.id == "all_at_once"));
        before = speed.amount;
    }
    CHECK(controlInfo(Control::arpeggioSpeed).choices.size() == 21);
    CHECK(laterOnes == "1_per_16_steps 1_per_8_steps 1_per_6_steps 1_per_4_steps 1_per_3_steps 3_per_8_steps "
                       "1_per_2_steps 2_per_3_steps 3_per_4_steps 5_per_4_steps 4_per_3_steps 3_per_2_steps "
                       "5_per_2_steps 5_per_step ");
}

TEST_CASE("the speeds of the LFO go from 32 steps to a quarter of one, and those that came later are marked")
{
    std::string laterOnes;
    double before = 33;
    const auto lengths = controlInfo(Control::lfoSteps).choices;
    for (const ControlChoice& length : lengths) {
        CAPTURE(length.id);
        laterOnes += length.cameLater ? std::string(length.id) + ' ' : "";
        CHECK(length.amount < before);
        before = length.amount;
    }
    CHECK(laterOnes == "0.33_steps 0.25_steps ");
    CHECK(lengths[lengths.size() - 3].amount == 0.5);
    CHECK(lengths[lengths.size() - 2].amount == 1.0 / 3); // Not rounded, whatever its id says.
    CHECK(lengths.back().amount == 0.25);
}

TEST_CASE("Speed starts with one pitch in a step, and a sound from a file that lacks it has four")
{
    const ControlInfo& speed = controlInfo(Control::arpeggioSpeed);
    CHECK(toStore(speed, speed.defaultValue) == ControlValue("1_per_step"));
    CHECK(toStore(speed, speed.whenMissing.value()) == ControlValue("4_per_step"));
    for (const Preset& preset : builtInPresets()) {
        CAPTURE(preset.sound.name);
        const bool isArcade = preset.sound.name.starts_with("Arcade");
        CHECK(preset.sound.controls.contains("arpeggio_speed") == isArcade);
        if (isArcade)
            CHECK(preset.sound.controls.at("arpeggio_speed") == ControlValue("4_per_step"));
    }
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

TEST_CASE("the built-in sounds with a pulse have the widths of the waves that they had before")
{
    std::map<std::string, double> widths;
    for (const Preset& preset : builtInPresets()) {
        const InstrumentSound sound(preset.sound);
        if (sound.choice<Waveform>(Control::waveform) == Waveform::pulse)
            widths[preset.sound.name] = double{sound[Control::width]};
    }
    CHECK(widths == std::map<std::string, double>{{"New Sound", 50.0}, {"Square Lead", 50.0}, {"Thin Lead", 12.5},
        {"Pluck", 25.0}, {"Arcade Major", 50.0}, {"Arcade Minor", 50.0}, {"Laser", 25.0}});
}
