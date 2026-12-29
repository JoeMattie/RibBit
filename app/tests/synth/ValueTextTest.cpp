#include "SynthRig.h"
#include "synth/ValueText.h"

using namespace iconsequence;

namespace {
ControlInfo numberControl(std::string_view unit, double lowest, double highest,
                          ControlScale scale = ControlScale::linear)
{
    return {.control = Control::volume,
            .id = "x",
            .name = "X",
            .group = "X",
            .explanation = "X",
            .unit = unit,
            .lowest = lowest,
            .highest = highest,
            .defaultValue = lowest,
            .scale = scale};
}

const auto duration = numberControl("ms", 1, 10000);
const auto frequency = numberControl("Hz", 20, 18000);
const auto percent = numberControl("%", -100, 100);
const auto semitones = numberControl("semitones", -36, 36, ControlScale::whole);
const auto cents = numberControl("cents", -100, 100, ControlScale::whole);
const auto steps = numberControl("steps", 0.25, 16);
const auto gain = numberControl("gain", 0, 2);
const auto pan = numberControl("pan", -100, 100);

struct Written {
    const ControlInfo* control;
    double value;
    const char* text;
};
const Written examples[] = {
    {&duration, 1, "1 ms"},
    {&duration, 12.34, "12.3 ms"},
    {&duration, 300, "300 ms"},
    {&duration, 1500, "1.5 s"},
    {&duration, 10000, "10 s"},
    {&frequency, 440, "440 Hz"},
    {&frequency, 2500, "2.5 kHz"},
    {&percent, 22, "+22%"},
    {&percent, 0, "0%"},
    {&percent, -40, "-40%"},
    {&semitones, 12, "+12 st"},
    {&semitones, -29, "-29 st"},
    {&cents, 8, "+8 ct"},
    {&cents, -100, "-100 ct"},
    {&steps, 1, "1 step"},
    {&steps, 0.25, "0.25 steps"},
    {&steps, 2, "2 steps"},
    {&gain, 0, "Silent"},
    {&gain, 1, "0 dB"},
    {&gain, 2, "+6 dB"},
    {&gain, 0.5, "-6 dB"},
    {&pan, 0, "Centre"},
    {&pan, -50, "50 L"},
    {&pan, 100, "100 R"},
};
} // namespace

TEST_CASE("values are written with the units that musicians use")
{
    for (const auto& example : examples)
        CHECK(valueText(*example.control, example.value) == juce::String{example.text});
}

TEST_CASE("a value that is rounded to 0 is shown without a minus, and one below it with one")
{
    CHECK(valueText(controlInfo(Control::fineTune), -0.0) == "0 ct"); // A drag that comes up from below stops here.
    CHECK(valueText(controlInfo(Control::tune), -0.0) == "0 st");
    CHECK(valueText(gain, 0.9999) == "0 dB");
    CHECK(valueText(gain, 0.98) == "-0.2 dB");

    for (const auto& info : controlTable()) {
        if (info.lowest >= 0 || info.unit == "pan")
            continue;
        CAPTURE(info.id);
        const auto zero = valueText(info, 0);
        CHECK(zero.startsWith("0"));
        for (const auto value : {-0.0, -0.001, -0.0049})
            CHECK(valueText(info, value) == zero);
        for (const auto value : {-0.01, -1.0, lowestNumber(info)})
            CHECK(valueText(info, value).startsWith("-"));
    }
}

TEST_CASE("a value that is typed as it is shown stays about the same")
{
    for (const auto& example : examples) {
        CAPTURE(example.text);
        const auto typed = valueFromText(*example.control, example.text, example.value);
        REQUIRE(typed);
        CHECK(valueText(*example.control, *typed) == juce::String{example.text});
    }
}

TEST_CASE("a number without a unit means the unit that is shown")
{
    CHECK(valueFromText(duration, "250", 300) == 250);
    CHECK(valueFromText(duration, "2", 1500) == 2000);  // Shown in seconds.
    CHECK(valueFromText(duration, "250", 1500) == 250); // 250 seconds cannot be meant.
    CHECK(valueFromText(frequency, "1.2k", 440) == doctest::Approx(1200));
    CHECK(valueFromText(frequency, "1,2 khz", 440) == doctest::Approx(1200));
    CHECK(valueFromText(duration, "0.5 s", 20) == 500);
    CHECK(valueFromText(gain, "-6", 1) == doctest::Approx(0.501).epsilon(0.001));
    CHECK(valueFromText(pan, "30L", 0) == -30);
    CHECK(valueFromText(pan, "-30", 0) == -30);
}

TEST_CASE("typing cannot go past the limits or break anything")
{
    CHECK(valueFromText(duration, "999999", 300) == 10000);
    CHECK(valueFromText(frequency, "1", 440) == 20);
    CHECK(valueFromText(semitones, "-90", 0) == -36);
    CHECK(valueFromText(semitones, "3.7", 0) == 4);
    CHECK_FALSE(valueFromText(duration, "", 300));
    CHECK_FALSE(valueFromText(duration, "loud", 300));
    CHECK_FALSE(valueFromText(duration, "-", 300));
}

TEST_CASE("choices that are amounts are written with their unit")
{
    const auto& length = test::smallTableControl("length");
    CHECK(valueText(length, 0) == "8 steps");
    CHECK(valueText(length, 2) == "1 step");
    CHECK(valueText(length, 3) == juce::String::fromUTF8("\xC2\xBD step"));
    CHECK(valueText(test::smallTableControl("chord"), 1) == "Major");
}

TEST_CASE("the speed of the LFO goes down to a third and a quarter of a step")
{
    const auto& speed = controlInfo(Control::lfoSteps);
    CHECK(valueText(speed, speed.highest) == juce::String::fromUTF8("¼ step"));
    CHECK(valueText(speed, speed.highest - 1) == juce::String::fromUTF8("⅓ step"));
    CHECK(valueText(speed, speed.highest - 2) == juce::String::fromUTF8("½ step"));
    CHECK(valueText(speed, speed.defaultValue) == "4 steps");
}

TEST_CASE("a pitch of the arpeggiator can be Off, and two octaves down are not")
{
    const auto& pitch = controlInfo(Control::arpeggio2);
    CHECK(valueText(pitch, pitch.lowest) == "Off");
    CHECK(valueText(pitch, -24) == "-24 st");
    CHECK(valueText(pitch, 4) == "+4 st");
    CHECK(valueFromText(pitch, "off", 4) == pitch.lowest);
    CHECK(valueFromText(pitch, "-24", 4) == -24);
    CHECK(valueFromText(pitch, "-25", 4) == -24); // A number never means Off.
    CHECK(valueFromText(pitch, "99", pitch.lowest) == 24);
}

TEST_CASE("a speed of the arpeggiator has the same short text everywhere, also in a menu")
{
    const auto& speed = controlInfo(Control::arpeggioSpeed);
    for (auto place = speed.lowest; place <= speed.highest; ++place) {
        const auto text = toText(speed.choices[static_cast<size_t>(place)].name);
        CHECK(valueText(speed, place) == text);
        CHECK(longValueText(speed, place) == text);
    }
}

TEST_CASE("a length can be Off, and 10 seconds are not")
{
    const auto& inMs = controlInfo(Control::lengthMs);
    CHECK(valueText(inMs, inMs.highest) == "Off");
    CHECK(valueText(inMs, 10000) == "10 s");
    CHECK(valueFromText(inMs, "off", 250) == inMs.highest);
    CHECK(valueFromText(inMs, "10 s", 250) == 10000);
    CHECK(valueFromText(inMs, "20 s", 250) == 10000);
    CHECK(valueFromText(inMs, "250", inMs.highest) == 250);
    CHECK_FALSE(valueFromText(duration, "off", 300));

    const auto& inSteps = controlInfo(Control::lengthSteps);
    CHECK(valueText(inSteps, inSteps.highest) == "Off");
    CHECK(valueText(inSteps, 0) == "0.1 steps");
    CHECK(valueText(inSteps, 9) == "1 step");
    CHECK(longValueText(inSteps, 9) == "1 step (1/16)");
    CHECK(longValueText(inSteps, 19) == "2 steps (1/8)");
    CHECK(longValueText(inSteps, 21) == "4 steps (1/4)");
    CHECK(longValueText(inSteps, 10) == "1.1 steps");
    CHECK(longValueText(inSteps, inSteps.highest) == "Off");
}

TEST_CASE("a length over 10 seconds or typed over Off falls back to milliseconds")
{
    const auto& inMs = controlInfo(Control::lengthMs);
    CHECK(valueFromText(inMs, "10.5", 1500) == 10.5);
    CHECK(valueFromText(inMs, "10", inMs.highest) == 10);
    CHECK(valueFromText(inMs, "60", inMs.highest) == 60);
    CHECK(valueFromText(inMs, "2 s", inMs.highest) == 2000);
    CHECK(valueFromText(inMs, "5", inMs.highest) == 10);
}

TEST_CASE("a unit that the page does not know is written as it stands in the table")
{
    const auto unheardOf = numberControl("sparks", 0, 10);
    CHECK(valueText(unheardOf, 3) == "3 sparks");
    CHECK(valueFromText(unheardOf, "4 sparks", 3) == 4);
}

TEST_CASE("every value in the real table can be written")
{
    for (const auto& info : controlTable())
        for (const double value : {info.lowest, info.defaultValue, info.highest}) {
            CAPTURE(info.id);
            CHECK(valueText(info, value).isNotEmpty());
        }
}
