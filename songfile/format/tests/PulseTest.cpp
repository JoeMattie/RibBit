#include "songfile/format/FileKind.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::with;
using test::withoutAppVersion;

namespace {

const SoundRules& rules = test::synthRules();
const std::string wave = "\"waveform\": \"square\"";
const std::vector<std::pair<std::string, double>> oldPulses{
    {"square", 50.0}, {"pulse_25", 25.0}, {"pulse_12", 12.5}, {"pulse_6", 6.25}};

std::string named(const std::string& name)
{
    return "\"waveform\": \"" + name + '"';
}

/// The settings that hold the wave and the width of a pulse, as a file has them.
std::string inFile(const std::string& name, const std::string& width)
{
    return named(name) + ",\n        \"width\": " + width;
}

OpenedSong opened(const std::string& text, const SoundRules& known = rules)
{
    auto song = songFromText(text, known);
    REQUIRE(song.ok());
    return std::move(song).value();
}

std::string written(const Song& song, const SoundRules& known = rules)
{
    const auto text = songToText(song, known);
    REQUIRE(text.ok());
    return withoutAppVersion(text.value());
}

/// The second instrument of the sample is the one with a pulse.
Song pulseOf(double width)
{
    Song song = opened(test::sampleSong()).song;
    song.instruments[1].controls["width"] = width;
    return song;
}

ControlValue settingOf(const Song& song, const std::string& id)
{
    return song.instruments[1].controls.at(id);
}

/// What releases knew before the control Width: test 34 and all before it.
SoundRules rulesBeforeWidth()
{
    SoundRules before = rules;
    std::erase_if(before.settings, [](const SettingRule& rule) { return rule.id == "width"; });
    SettingRule& waves = *std::ranges::find(before.settings, std::string("waveform"), &SettingRule::id);
    waves.choices = {"sine", "triangle", "stair_triangle", "saw", "stair_saw", "square", "pulse_25", "pulse_12",
        "pulse_6", "bump", "organ", "chime", "voice", "tear", "metal", "crunch", "hiss", "clap"};
    waves.startingValue = waves.whenMissing = "square";
    REQUIRE(findProblem(before) == std::nullopt);
    return before;
}

} // namespace

TEST_CASE("the four old waves open as a pulse of their width, and are saved as before")
{
    for (const auto& [name, width] : oldPulses) {
        CAPTURE(name);
        const std::string text = with(test::sampleSong(), wave, named(name));
        const OpenedSong song = opened(text);
        CHECK(settingOf(song.song, "waveform") == ControlValue("pulse"));
        CHECK(settingOf(song.song, "width") == ControlValue(width));
        CHECK(song.report.repairs.empty());
        CHECK_FALSE(song.report.newer);
        CHECK_FALSE(song.report.keepOriginal());
        CHECK(written(song.song) == withoutAppVersion(text)); // Also "formatVersion": 2.
    }
}

TEST_CASE("a pulse of another width names the nearest old wave, keeps its width, and is a newer file")
{
    for (const auto& [width, name] : std::vector<std::pair<std::string, std::string>>{
             {"5.0", "pulse_6"}, {"6.26", "pulse_6"}, {"9.37", "pulse_6"},
             {"9.375", "pulse_12"}, {"12.0", "pulse_12"}, {"18.7", "pulse_12"}, // In the middle, it is the wider one.
             {"18.75", "pulse_25"}, {"30.0", "pulse_25"}, {"37.4", "pulse_25"},
             {"37.5", "square"}, {"49.99", "square"}}) {
        CAPTURE(width);
        std::string text = with(test::sampleSong(), wave, inFile(name, width));
        text = with(text, "\"formatVersion\": 2", "\"formatVersion\": 3");
        const Song song = pulseOf(std::stod(width));
        CHECK(written(song) == withoutAppVersion(text));

        const OpenedSong again = opened(text);
        CHECK(again.song == song);
        CHECK(again.report.repairs.empty());
        CHECK_FALSE(again.report.newer);
        CHECK_FALSE(again.report.keepOriginal());
    }
}

TEST_CASE("the sample files with a width open, and are written back as they are")
{
    const std::string text = test::fileWithWidth("Sample.rib");
    const OpenedSong song = opened(text);
    CHECK(song.song == pulseOf(30));
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(written(song.song) == withoutAppVersion(text));

    const std::string soundText = test::fileWithWidth("Sample.bit");
    const OpenedSound sound = soundFromText(soundText, rules).value();
    CHECK(sound.sound.controls.at("waveform") == ControlValue("pulse"));
    CHECK(sound.sound.controls.at("width") == ControlValue(7.25));
    CHECK_FALSE(sound.report.keepOriginal());
    CHECK(withoutAppVersion(soundToText(sound.sound, rules).value()) == withoutAppVersion(soundText));
}

TEST_CASE("only a width that the old waves do not have makes a file newer, in a song and in a sound")
{
    const auto isNewer = [](const Instrument& sound) {
        const std::string file = soundToText(sound, rules).value();
        Song asInstrument = makeNewSong();
        asInstrument.instruments[0] = sound;
        Song asSaved = makeNewSong();
        asSaved.savedSounds = {sound};
        const bool newer = file.find("\"formatVersion\": 2") != std::string::npos;
        CHECK(newer != (file.find("\"formatVersion\": 1") != std::string::npos));
        CHECK(file.find("\"oldestReader\": 1") != std::string::npos);
        for (const Song& song : {asInstrument, asSaved}) {
            const std::string text = written(song);
            CHECK(text.find(newer ? "\"formatVersion\": 3" : "\"formatVersion\": 2") != std::string::npos);
            CHECK(text.find("\"oldestReader\": 2") != std::string::npos);
            CHECK((text.find("\"width\"") != std::string::npos) == newer);
        }
        const OpenedSound back = soundFromText(file, rules).value();
        CHECK(back.sound == finishedSound(sound, rules));
        CHECK_FALSE(back.report.keepOriginal());
        return newer;
    };
    const auto sound = [](const std::string& waveform, double width) {
        return Instrument{.name = "Test", .controls = {{"waveform", waveform}, {"width", width}}};
    };
    CHECK_FALSE(isNewer({.name = "Test", .controls = {}}));
    for (const auto& [name, width] : oldPulses)
        CHECK_FALSE(isNewer(sound("pulse", width)));
    CHECK(isNewer(sound("pulse", 30)));
    CHECK(isNewer(sound("pulse", 6.3)));
    // The app may remember a width while another wave plays. Nobody hears it, and it is not saved.
    CHECK_FALSE(isNewer(sound("saw", 30)));
    CHECK(finishedSound(sound("saw", 30), rules).controls.at("width") == ControlValue(50.0));
}

TEST_CASE("an older release opens a song with a new width, plays the nearest old wave, and loses nothing")
{
    const SoundRules before = rulesBeforeWidth();
    const std::string file = songToText(pulseOf(30), rules).value();
    OpenedSong there = opened(file, before);
    CHECK(there.report.newer);
    CHECK(there.report.keepOriginal()); // So Save asks for a new name.
    CHECK_FALSE(there.report.losesParts);
    CHECK(there.report.repairs.empty());
    CHECK(there.report.newerParts.kept() == std::vector<std::string>{"Instrument 2: width"});
    CHECK(settingOf(there.song, "waveform") == ControlValue("pulse_25"));

    there.song.instruments[1].controls["cutoff"] = 987.5;
    const OpenedSong back = opened(songToText(there.song, before).value());
    CHECK(settingOf(back.song, "waveform") == ControlValue("pulse"));
    CHECK(settingOf(back.song, "width") == ControlValue(30.0));
    CHECK(settingOf(back.song, "cutoff") == ControlValue(987.5));
    CHECK_FALSE(back.report.keepOriginal());

    // Another wave that a person chooses there is what counts here.
    for (const auto& [chosen, width] : std::vector<std::pair<std::string, double>>{
             {"square", 50}, {"pulse_12", 12.5}, {"pulse_6", 6.25}, {"saw", 50}}) {
        CAPTURE(chosen);
        there.song.instruments[1].controls["waveform"] = chosen;
        const OpenedSong other = opened(songToText(there.song, before).value());
        CHECK(settingOf(other.song, "waveform") == ControlValue(chosen == "saw" ? "saw" : "pulse"));
        CHECK(settingOf(other.song, "width") == ControlValue(width));
        CHECK(other.report.repairs.empty());
        CHECK_FALSE(other.report.newer);
    }
}

TEST_CASE("a damaged width is repaired")
{
    for (const auto& [name, width, expected] : std::vector<std::tuple<std::string, std::string, double>>{
             {"square", "80", 50}, {"pulse_6", "2", 5}, {"pulse_12", "\"wide\"", 12.5}, {"pulse_6", "null", 6.25},
             {"pulse_25", "1e999", 25}}) {
        CAPTURE(width);
        const OpenedSong song = opened(with(test::sampleSong(), wave, inFile(name, width)));
        CHECK(settingOf(song.song, "waveform") == ControlValue("pulse"));
        CHECK(settingOf(song.song, "width") == ControlValue(expected));
        CHECK(song.report.repairs.kept() == std::vector<std::string>{"Instrument 2: width"});
    }
}

TEST_CASE("the name that the wave has in the app opens too")
{
    const OpenedSong song = opened(with(test::sampleSong(), wave, inFile("pulse", "30")));
    CHECK(song.song == pulseOf(30));
    CHECK(song.report.repairs.empty());
}

TEST_CASE("a wave of a later version keeps its width")
{
    const OpenedSong song = opened(with(test::sampleSong(), wave, inFile("drawn", "30")));
    CHECK(settingOf(song.song, "waveform") == ControlValue("drawn"));
    CHECK(settingOf(song.song, "width") == ControlValue(30.0));
    CHECK(opened(songToText(song.song, rules).value()).song == song.song);
}
