#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/SoundState.h"

#include <doctest/doctest.h>

#include <set>
#include <string>

using namespace iconsequence;

namespace {

const SoundRules& rules = test::synthRules();

const Instrument bass{.name = "Bass", .controls = {{"tune", 12.0}, {"cutoff", 440.5}}};

Instrument fromItsFile(const Instrument& sound, const SoundRules& rulesOfReader)
{
    const auto text = soundToText(sound, rules);
    REQUIRE(text.ok());
    const auto read = soundFromText(text.value(), rulesOfReader);
    REQUIRE(read.ok());
    return read.value().sound;
}

Instrument with(Instrument sound, const std::string& id, const ControlValue& value)
{
    sound.controls.insert_or_assign(id, value);
    return sound;
}

} // namespace

TEST_CASE("the state of a sound is the same with another name and colour, and with all settings spelled out")
{
    const std::string state = stateOf(bass, rules);
    CHECK(state == "49-6743ab90e49a4be3"); // Songs have it. If it ever changes, Save asks once more in each of them.
    Instrument other = bass;
    other.name = "Low";
    other.colour = OwnColour{};
    other.sound = Identity();
    CHECK(stateOf(other, rules) == state);
    CHECK(stateOf(finishedSound(bass, rules), rules) == state);
    CHECK(stateOf(fromItsFile(bass, rules), rules) == state);
}

TEST_CASE("each change of a setting, a drawn wave or an oscillator gives a sound another state")
{
    Instrument drum = bass;
    drum.isDrum = true;
    Instrument second = bass;
    second.otherOscillators[0] = {{"tune", 7.0}};
    Instrument secondOff = second;
    secondOff.otherOscillators[0].emplace(oscillatorSwitch, std::string(oscillatorIsOff));
    Instrument third = bass;
    third.otherOscillators[1] = second.otherOscillators[0];
    const Instrument drawn = with(bass, "waveform", "drawn");
    const std::string wave(drawnWaveSetting);
    const std::vector<Instrument> sounds{bass, with(bass, "tune", 11.0), with(bass, "cutoff", 440.50000000000006),
        with(bass, "waveform", "saw"), with(bass, "from_later", UnknownValue{"[1]"}),
        with(bass, "from_later", UnknownValue{"[2]"}), drum, second, secondOff, third,
        with(drawn, wave, DrawnWave{"Mine", {0, 100}}), with(drawn, wave, DrawnWave{"Mine", {0, 101}}),
        with(drawn, wave, DrawnWave{"Yours", {0, 100}})};
    std::set<std::string> states;
    for (const Instrument& sound : sounds) {
        states.insert(stateOf(sound, rules));
        CHECK(stateOf(fromItsFile(sound, rules), rules) == stateOf(sound, rules));
    }
    CHECK(states.size() == sounds.size());
}

TEST_CASE("a later app that has one more setting finds the same state, until somebody changes that one")
{
    SoundRules later = rules;
    later.settings.push_back({.id = "shine", .highest = 100, .leftOutUnlessChanged = true, .startingValue = 70.0,
                              .whenMissing = 0.0});
    const Instrument opened = fromItsFile(bass, later);
    REQUIRE(opened.controls.at("shine") == ControlValue{0.0});
    CHECK(stateOf(opened, later) == stateOf(bass, rules));
    CHECK(stateOf(with(opened, "shine", 5.0), later) != stateOf(bass, rules));
}
