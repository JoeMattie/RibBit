// Oscillators 2 to 4 and the volume of the whole sound in the files.

#include "songfile/format/FileLimits.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::with;
using test::withoutAppVersion;

namespace {

const SoundRules& rules = test::synthRules();
const ControlValues saw{{"oscillator", "on"}, {"waveform", "saw"}, {"tune", 7.0}, {"width", 20.0}};

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::string version(int number)
{
    return "\"formatVersion\": " + std::to_string(number) + ',';
}

OpenedSound opened(const std::string& text)
{
    auto sound = soundFromText(text, rules);
    REQUIRE(sound.ok());
    return std::move(sound).value();
}

OpenedSong openedSong(const std::string& text)
{
    auto song = songFromText(text, rules);
    REQUIRE(song.ok());
    return std::move(song).value();
}

Instrument soundWith(const ControlValues& second, const ControlValues& third = {}, const ControlValues& fourth = {})
{
    return {.name = "Test", .controls = {}, .otherOscillators = {second, third, fourth}};
}

Song songWith(const Instrument& sound)
{
    Song song = test::songWithoutMasterEffects();
    song.instruments[0] = sound;
    return song;
}

std::string textOf(const Instrument& sound)
{
    return soundToText(sound, rules).value();
}

/// A sound file in which this stands for the list of the other oscillators.
OpenedSound openedWithList(const std::string& list)
{
    const std::string plain = textOf({.name = "Test", .controls = {}});
    return opened(with(plain, "\"waveform\": \"square\"", "\"oscillators\": " + list + ", \"waveform\": \"square\""));
}

using Lines = std::vector<std::string>;

} // namespace

TEST_CASE("the sample files with four oscillators open with every value, and are written back as they are")
{
    const std::string soundText = test::fileWithOscillators("Sample.bit");
    const OpenedSound sound = opened(soundText);
    CHECK_FALSE(sound.report.keepOriginal());
    CHECK(withoutAppVersion(textOf(sound.sound)) == withoutAppVersion(soundText));

    CHECK(sound.sound.controls.at("waveform") == ControlValue("chime"));
    CHECK(sound.sound.controls.at("sound_volume") == ControlValue(0.75));
    const auto& others = sound.sound.otherOscillators;
    const ControlValues second{
        {"attack", 3.5},           {"cutoff", 987.25},       {"decay", 654.5},        {"filter_type", "high"},
        {"length_ms", "off"},      {"length_steps", "2_steps"}, {"length_sync", "off"}, {"lfo_amount", 12.25},
        {"lfo_hz", 7.5},           {"lfo_shape", "ramp"},    {"lfo_steps", "8_steps"}, {"lfo_sync", "off"},
        {"lfo_target", "pan"},     {"oscillator", "on"},     {"pan", 60.5},           {"release", 1234.5},
        {"resonance", 17.25},      {"sub_level", 5.5},       {"sub_octave", 1.0},     {"sustain", 33.25},
        {"sweep_time", 77.5},      {"sweep_to_cutoff", -2.25}, {"sweep_to_pitch", 11.5}, {"tune", 7.0},
        {"volume", 0.45},          {"waveform", "saw"},      {"width", 20.5}};
    CHECK(others[0] == second);
    CHECK(others[1].empty());
    CHECK(others[2].at("oscillator") == ControlValue("off"));
    CHECK(others[2].at("waveform") == ControlValue("pulse"));
    CHECK(others[2].at("width") == ControlValue(12.5));
    CHECK(others[2].at("volume") == ControlValue(1.75));
    CHECK(isOn(others[0]));
    CHECK_FALSE(isOn(others[1]));
    CHECK_FALSE(isOn(others[2]));

    const std::string text = test::fileWithOscillators("Sample.rib");
    const OpenedSong song = openedSong(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(songToText(song.song, rules).value()) == withoutAppVersion(text));
    CHECK(song.song.instruments[0].controls == sound.sound.controls);
    CHECK(song.song.instruments[0].otherOscillators == others);
    CHECK_FALSE(hasOtherOscillators(song.song.instruments[1]));
}

TEST_CASE("only an LFO of less than half a step makes a file newer, in each oscillator and in a note")
{
    const SettingRule& lengths = *rules.find("lfo_steps");
    CHECK(lengths.laterChoices == std::vector<std::string>{"0.33_steps", "0.25_steps"});
    for (const std::string& length : lengths.choices) {
        CAPTURE(length);
        const bool isNew = isLaterChoice(lengths, length);
        const Instrument first{.name = "Test", .controls = {{"lfo_steps", length}}};
        const Instrument third = soundWith({}, {{"lfo_steps", length}});
        for (const Instrument& sound : {first, third}) {
            const std::string file = textOf(sound);
            CHECK(has(file, version(8)) == isNew);
            CHECK_FALSE(opened(file).report.keepOriginal());
            CHECK(opened(file).sound == finishedSound(sound, rules));
        }
        Song inSound = songWith(first), inThird = songWith(third), saved = test::songWithoutMasterEffects(),
             automated = saved;
        saved.savedSounds = {third};
        automated.patterns[0].automation[{0, 4}].changes = {{"instrument.1.lfo_steps", length}};
        for (const Song& song : {inSound, inThird, saved, automated}) {
            const Song finished = finishedSong(song, rules);
            const std::string text = songToText(finished, rules).value();
            CHECK(has(text, version(partsOfStepVersion)) == isNew);
            CHECK(openedSong(text).song == finished);
            CHECK_FALSE(openedSong(text).report.keepOriginal());
        }
    }
}

TEST_CASE("only a sound that uses them makes a file newer, so older releases open all others without a message")
{
    const auto check = [](const Instrument& sound, int soundVersion, int songVersion) {
        const std::string file = textOf(sound);
        CHECK(has(file, version(soundVersion)));
        CHECK(has(file, "\"oldestReader\": 1,"));
        Song asSaved = test::songWithoutMasterEffects();
        asSaved.savedSounds = {sound};
        for (const Song& song : {songWith(sound), asSaved}) {
            const std::string text = songToText(song, rules).value();
            CHECK(has(text, version(songVersion)));
            CHECK(has(text, "\"oldestReader\": 2,"));
        }
    };
    Instrument plain{.name = "Test", .controls = {{"sound_volume", 1.0}}};
    check(plain, 1, 2);
    CHECK_FALSE(has(textOf(plain), "sound_volume"));
    CHECK_FALSE(has(textOf(plain), "oscillator"));
    CHECK(opened(textOf(plain)).sound.controls.at("sound_volume") == ControlValue(1.0));

    plain.controls["sound_volume"] = 0.5;
    check(plain, 4, songFile.oscillatorVersion);
    CHECK(has(textOf(plain), "\"sound_volume\": 0.5"));
    CHECK(opened(textOf(plain)).sound == finishedSound(plain, rules));

    check(soundWith(saw), 4, songFile.oscillatorVersion);
    check(soundWith({}, {}, {{"oscillator", "off"}}), 4, songFile.oscillatorVersion);
}

TEST_CASE("each oscillator comes back in its place with all its settings, and the ones that were never on stay so")
{
    const ControlValues silent{{"oscillator", "off"}, {"waveform", "hiss"}};
    for (const Instrument& sound : {soundWith(saw), soundWith({}, saw), soundWith({}, {}, saw), soundWith(silent, {}, saw),
                                    soundWith(saw, silent), soundWith(saw, saw, saw), soundWith({}, silent)}) {
        const Instrument finished = finishedSound(sound, rules);
        for (std::size_t index = 0; index < sound.otherOscillators.size(); ++index) {
            const ControlValues& before = sound.otherOscillators[index];
            const ControlValues& after = finished.otherOscillators[index];
            CHECK(after.empty() == before.empty());
            CHECK(isOn(after) == isOn(before));
            if (!after.empty())
                CHECK(after.size() == rulesOfOscillator(rules).settings.size());
            for (const char* ofAll : {"glide_time", "sound_volume", "chord", "roll"})
                CHECK_FALSE(after.contains(ofAll));
        }
        const OpenedSound back = opened(textOf(sound));
        CHECK(back.sound == finished);
        CHECK_FALSE(back.report.keepOriginal());
        const OpenedSong song = openedSong(songToText(songWith(sound), rules).value());
        CHECK(song.song.instruments[0] == finished);
        CHECK_FALSE(song.report.keepOriginal());
    }
    CHECK_FALSE(has(textOf(soundWith(saw)), "null"));
    CHECK(has(textOf(soundWith({}, {}, saw)), "\"oscillators\": [\n        null,\n        null,\n        {"));
}

TEST_CASE("a release that does not know them writes them back under its own version number, and nothing is lost")
{
    const std::string text = test::fileWithOscillators("Sample.bit");
    const OpenedSound back = opened(with(text, version(4), version(1)));
    CHECK(back.sound == opened(text).sound);
    CHECK_FALSE(back.report.keepOriginal());
}

TEST_CASE("the settings of an oscillator that are missing or wrong are put right, each with the name of its place")
{
    const OpenedSound empty = openedWithList("[{}]");
    CHECK_FALSE(empty.report.keepOriginal());
    CHECK(isOn(empty.sound.otherOscillators[0]));
    CHECK(empty.sound.otherOscillators == finishedSound(soundWith({{"oscillator", "on"}}), rules).otherOscillators);

    const OpenedSound wrong = openedWithList(R"([{"cutoff": 1, "tune": 2.5, "volume": "loud"}, null, {"oscillator": 1}])");
    CHECK(wrong.report.repairs.kept() == Lines{"The sound, oscillator 2: cutoff, tune, volume",
                                              "The sound, oscillator 4: oscillator"});
    CHECK(wrong.sound.otherOscillators[0].at("cutoff") == ControlValue(20.0));
    CHECK(wrong.sound.otherOscillators[0].at("tune") == ControlValue(3.0));
    CHECK(wrong.sound.otherOscillators[0].at("volume") == ControlValue(1.0));
    CHECK(wrong.sound.otherOscillators[1].empty());
    CHECK(isOn(wrong.sound.otherOscillators[2]));
}

TEST_CASE("a damaged list of oscillators costs only what is damaged")
{
    for (const char* list : {"null", "1", "\"saw\"", "{\"waveform\": \"saw\"}"}) {
        CAPTURE(list);
        const OpenedSound sound = openedWithList(list);
        CHECK(sound.report.repairs.kept() == Lines{"The sound: oscillators"});
        CHECK_FALSE(hasOtherOscillators(sound.sound));
    }
    CHECK_FALSE(openedWithList("[]").report.keepOriginal());
    CHECK_FALSE(openedWithList("[null, null, null]").report.keepOriginal());

    const OpenedSound oneOf = openedWithList(R"([3, {"waveform": "saw"}])");
    CHECK(oneOf.report.repairs.kept() == Lines{"The sound, oscillator 2: all of it"});
    CHECK_FALSE(isOn(oneOf.sound.otherOscillators[0]));
    CHECK(oneOf.sound.otherOscillators[1].at("waveform") == ControlValue("saw"));

    const OpenedSound five = openedWithList(R"([{}, {}, {}, {"waveform": "saw"}, {}])");
    CHECK(five.report.repairs.kept() == Lines{"The sound, oscillator 5: left out, because a sound has 4 at most"});
    CHECK(isOn(five.sound.otherOscillators[2]));

    const OpenedSound twice = openedWithList(R"([{"waveform": "saw"}], "oscillators": [{}, {}])");
    CHECK(twice.report.repairs.kept() == Lines{"The sound: oscillators"});
    CHECK(twice.sound.otherOscillators[0].at("waveform") == ControlValue("saw"));
    CHECK(twice.sound.otherOscillators[1].empty());
}

TEST_CASE("what a later version puts into an oscillator is kept, and the message names the oscillator")
{
    const OpenedSound sound =
        openedWithList(R"([null, {"waveform": "painted", "detune": 4.50, "chord": "major", "oscillator": "solo"}])");
    CHECK(sound.report.newer);
    CHECK(sound.report.repairs.empty());
    CHECK_FALSE(sound.report.losesParts);
    CHECK(sound.report.newerParts.kept() == Lines{"The sound, oscillator 3: waveform, detune, chord, oscillator"});
    const ControlValues& third = sound.sound.otherOscillators[1];
    CHECK(third.at("detune") == ControlValue(UnknownValue{"4.50"}));
    CHECK(third.at("chord") == ControlValue(UnknownValue{"\"major\""}));
    CHECK(isOn(third));
    const std::string written = textOf(sound.sound);
    CHECK(has(written, "\"detune\": 4.50"));
    CHECK(opened(written).sound == sound.sound);
}

TEST_CASE("all oscillators of a sound share the room for unknown settings")
{
    const auto fits = [](std::size_t first, std::size_t second, std::size_t fourth) {
        Instrument sound = soundWith(saw, {}, saw);
        if (first > 0)
            sound.controls["x"] = test::unknownSettingOf(first);
        // They stand 4 spaces further to the right.
        sound.otherOscillators[0]["x"] = test::unknownSettingOf(second - 4);
        sound.otherOscillators[2]["x"] = test::unknownSettingOf(fourth - 4);
        const bool asSong = checkSongFits(songWith(sound), rules).ok();
        CHECK(soundToText(sound, rules).ok() == asSong);
        return asSong;
    };
    CHECK(fits(0, 100'000, mostUnknownBytes - 100'000));
    CHECK_FALSE(fits(0, 100'000, mostUnknownBytes - 100'000 + 1));
    CHECK(fits(50'000, 100'000, mostUnknownBytes - 150'000));
    CHECK_FALSE(fits(50'000, 100'000, mostUnknownBytes - 150'000 + 1));

    const std::string most = test::unknownSettingOf(mostUnknownBytes / 2).json;
    const std::string plain = textOf({.name = "Test", .controls = {}});
    const std::string list = "\"oscillators\": [{\"x\": " + most + "}, {\"x\": " + most + "}], \"waveform\": \"square\"";
    const auto tooBig = soundFromText(with(plain, "\"waveform\": \"square\"", list), rules);
    REQUIRE_FALSE(tooBig.ok());
    CHECK(tooBig.error().message == "This sound is too big to open.");
}

TEST_CASE("a setting of an oscillator that no file can hold is refused")
{
    Instrument sound = soundWith(saw);
    sound.otherOscillators[0]["x"] = UnknownValue{"["};
    CHECK(soundToText(sound, rules).error().kind == ErrorKind::refused);
    CHECK(checkSongFits(songWith(sound), rules).error().kind == ErrorKind::refused);

    sound.otherOscillators[0]["x"] = std::numeric_limits<double>::infinity();
    CHECK(findProblem(songWith(sound)));
    sound.otherOscillators[0].erase("x");
    CHECK_FALSE(findProblem(songWith(sound)));
}

TEST_CASE("two sounds that differ only in another oscillator are not the same")
{
    CHECK(soundWith(saw) == soundWith(saw));
    CHECK(soundWith(saw) != soundWith({}));
    CHECK(soundWith(saw) != soundWith({}, saw));
}
