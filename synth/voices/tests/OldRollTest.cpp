#include "synth/instruments/ControlTable.h"
#include "synth/instruments/OldChords.h"
#include "synth/instruments/Presets.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

const Instrument rolled{.name = "Old game",
                        .controls = {{"waveform", "saw"}, {"chord", "minor"}, {"roll", "3_per_step"}, {"cutoff", 900.0}}};

Instrument with(Instrument sound, const std::string& id, const ControlValue& value)
{
    sound.controls[id] = value;
    return sound;
}

} // namespace

TEST_CASE("the arpeggiator gets the notes of the chord and the speed of Roll, and everything else stays")
{
    Instrument expected = rolled;
    for (const auto& [id, value] : ControlValues{{"chord", "off"}, {"roll", "off"}, {"arpeggio_1", 0.0},
             {"arpeggio_2", 3.0}, {"arpeggio_3", 7.0}, {"arpeggio_4", "off"}, {"arpeggio_5", "off"},
             {"arpeggio_speed", "3_per_step"}, {"arpeggio", "on"}})
        expected.controls[id] = value;
    CHECK(withArpeggiatorForRoll(rolled) == expected);
    CHECK(withArpeggiatorForRoll(expected) == expected);
    CHECK(withArpeggiatorForRoll(with(rolled, "chord", "minor_7")).controls.at("arpeggio_4") == ControlValue(10.0));
}

TEST_CASE("where Roll did nothing, the arpeggiator stays off, but a noise keeps the notes for another wave")
{
    const Instrument alone = with(rolled, "chord", "off");
    CHECK(withArpeggiatorForRoll(alone) == with(alone, "roll", "off"));
    const Instrument noise = with(rolled, "waveform", "crunch");
    CHECK(withArpeggiatorForRoll(noise)
        == with(with(withArpeggiatorForRoll(rolled), "waveform", "crunch"), "arpeggio", "off"));
}

TEST_CASE("a chord without Roll, and one that a later version made, are left alone")
{
    for (const Instrument& other :
        {with(rolled, "roll", "off"), with(rolled, "roll", "9_per_step"), with(rolled, "chord", "later")}) {
        CHECK(withArpeggiatorForRoll(other) == other);
    }
}

TEST_CASE("a sound differs from what it was with Roll only by a sub, by other oscillators and by Crunch")
{
    Song song = makeNewSong();
    song.instruments = {rolled};
    ControlChanges& changes = song.patterns.front().automation[{0, 8}].changes;
    const auto differs = [&](const Instrument& sound) {
        song.instruments[0] = sound;
        return movesMoreThanRoll(sound, song, 1);
    };
    const Instrument withSub = with(rolled, "sub_level", 1.0);
    const Instrument noise = with(rolled, "waveform", "crunch");
    Instrument withMore = rolled;
    withMore.otherOscillators[1] = {{"oscillator", "on"}};

    CHECK_FALSE(differs(rolled));
    CHECK_FALSE(differs(with(rolled, "sub_level", 0.0)));
    CHECK(differs(withSub));
    CHECK(differs(withMore));
    CHECK(movesMoreThanRoll(withSub, song, 0)); // As a saved sound.
    withMore.otherOscillators[1]["oscillator"] = "off";
    CHECK_FALSE(differs(withMore));
    for (const auto& [setting, value] : {std::pair("roll", "off"), std::pair("chord", "off"), std::pair("waveform", "hiss")})
        CHECK_FALSE(differs(with(withSub, setting, value))); // Nothing moved, and nothing does now.
    CHECK_FALSE(differs(noise));

    changes = {{"instrument.1.sub_level", 0.0}, {"instrument.2.sub_level", 40.0}, {"instrument.1.waveform", "hiss"}};
    CHECK_FALSE(differs(rolled));
    changes = {{"instrument.1.sub_level", 40.0}};
    CHECK(differs(rolled));
    CHECK_FALSE(movesMoreThanRoll(rolled, song, 0));
    changes = {{"instrument.1.waveform", "crunch"}};
    CHECK(differs(rolled));
    CHECK_FALSE(differs(noise));
    changes = {{"instrument.1.waveform", "saw"}};
    CHECK(differs(noise));
    CHECK_FALSE(differs(with(rolled, "waveform", "hiss")));
}

TEST_CASE("a song from a file gets arpeggiators for Roll and oscillators for the other chords, also in its saved sounds")
{
    const Instrument pad = with(rolled, "roll", "off");
    Song song = makeNewSong();
    song.instruments = {rolled, pad};
    song.savedSounds = {pad, rolled};
    const Song after = broughtUpToDate(song);
    CHECK(after.instruments == std::vector{withArpeggiatorForRoll(rolled), withOscillatorsForChord(pad)});
    CHECK(after.savedSounds == std::vector{withOscillatorsForChord(pad), withArpeggiatorForRoll(rolled)});
    CHECK(broughtUpToDate(rolled) == after.instruments[0]);
    CHECK(broughtUpToDate(pad) == after.instruments[1]);
    CHECK(broughtUpToDate(after) == after);
}

TEST_CASE("a noise with Roll gets the arpeggiator only when an automation note turns it into a tone")
{
    const Instrument noise = with(rolled, "waveform", "hiss");
    Song song = makeNewSong();
    song.instruments = {noise};
    CHECK(broughtUpToDate(song).instruments[0].controls.at("arpeggio") == ControlValue("off"));
    song.patterns.front().automation[{0, 8}].changes = {{"instrument.1.waveform", "clap"}};
    CHECK(broughtUpToDate(song).instruments[0].controls.at("arpeggio") == ControlValue("off"));
    song.patterns.front().automation[{0, 8}].changes = {{"instrument.1.waveform", "saw"}};
    const ControlValues after = broughtUpToDate(song).instruments[0].controls;
    CHECK(after.at("arpeggio") == ControlValue("on"));
    CHECK(after.at("arpeggio_2") == ControlValue(3.0));
    CHECK(after.at("roll") == ControlValue("off"));
}

TEST_CASE("both Arcade sounds are what they were with Roll")
{
    for (const auto& [name, chord] : {std::pair("Arcade Major", "major"), std::pair("Arcade Minor", "minor")}) {
        CAPTURE(name);
        const auto presets = builtInPresets();
        const auto preset = std::ranges::find(presets, name, [](const Preset& each) { return each.sound.name; });
        REQUIRE(preset != presets.end());
        Instrument now = preset->sound;
        CHECK_FALSE(now.controls.contains("roll"));
        now.controls["chord"] = now.controls["roll"] = std::string("off");

        Instrument before = preset->sound;
        std::erase_if(before.controls, [](const auto& setting) { return setting.first.starts_with("arpeggio"); });
        before.controls["chord"] = std::string(chord);
        before.controls["roll"] = std::string("4_per_step");
        const InstrumentSound wanted(withArpeggiatorForRoll(before));
        const InstrumentSound sound(now);
        for (const ControlInfo& info : controlTable()) {
            CAPTURE(info.id);
            CHECK(sound[info.control] == wanted[info.control]);
        }
    }
}
