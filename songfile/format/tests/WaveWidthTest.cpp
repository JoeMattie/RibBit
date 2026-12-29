#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::with;
using test::withoutAppVersion;

// The width of a pulse is in PulseTest.cpp.

namespace {

const SoundRules& rules = test::synthRules();
const std::vector<std::string> wavesWithOwnName{
    "sine", "triangle", "stair_triangle", "saw", "stair_saw", "bump", "organ", "chime", "voice", "tear", "metal", "crunch"};

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::string version(int number)
{
    return "\"formatVersion\": " + std::to_string(number) + ',';
}

OpenedSong opened(const std::string& text, const SoundRules& known = rules)
{
    auto song = songFromText(text, known);
    REQUIRE(song.ok());
    return std::move(song).value();
}

Instrument sound(const std::string& wave, double width)
{
    return {.name = "Test", .controls = {{"waveform", wave}, {"width", width}}};
}

Song songOf(const std::string& wave, double width)
{
    Song song = test::songWithoutMasterEffects();
    song.instruments[0] = finishedSound(sound(wave, width), rules);
    return song;
}

ControlValue settingOf(const Song& song, const std::string& id)
{
    return song.instruments[0].controls.at(id);
}

/// A sine with this in its file, beside the wave.
OpenedSong openedSine(const std::string& settings)
{
    const std::string text = songToText(songOf("sine", 50), rules).value();
    return opened(with(text, "\"waveform\": \"sine\"", settings + ", \"waveform\": \"sine\""));
}

} // namespace

TEST_CASE("each wave writes its width under a name of its own, and comes back with it")
{
    for (const std::string& wave : wavesWithOwnName)
        for (const auto& [width, inFile] : std::vector<std::pair<double, std::string>>{
                 {5, "5.0"}, {12.5, "12.5"}, {25, "25.0"}, {37.4, "37.4"}, {49.99, "49.99"}}) {
            CAPTURE(wave);
            CAPTURE(width);
            const std::string text = songToText(songOf(wave, width), rules).value();
            CHECK(has(text, version(4)));
            CHECK(has(text, "\"oldestReader\": 2,"));
            CHECK(has(text, "\"" + wave + "_width\": " + inFile));
            CHECK(has(text, "\"waveform\": \"" + wave + '"'));
            CHECK_FALSE(has(text, "\"width\""));

            const OpenedSong again = opened(text);
            CHECK(again.song == songOf(wave, width));
            CHECK_FALSE(again.report.keepOriginal());

            const std::string file = soundToText(sound(wave, width), rules).value();
            CHECK(has(file, version(3)));
            CHECK(has(file, "\"oldestReader\": 1,"));
            CHECK(has(file, "\"" + wave + "_width\": " + inFile));
            const OpenedSound back = soundFromText(file, rules).value();
            CHECK(back.sound == finishedSound(sound(wave, width), rules));
            CHECK_FALSE(back.report.keepOriginal());
        }
}

TEST_CASE("the sample files with a width of another wave open, and are written back as they are")
{
    const std::string text = test::fileWithWaveWidth("Sample.rib");
    const OpenedSong song = opened(text);
    CHECK(settingOf(song.song, "waveform") == ControlValue("chime"));
    CHECK(settingOf(song.song, "width") == ControlValue(12.5));
    CHECK(song.song.instruments[1].controls.at("width") == ControlValue(30.0));
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(songToText(song.song, rules).value()) == withoutAppVersion(text));

    const std::string soundText = test::fileWithWaveWidth("Sample.bit");
    const OpenedSound voice = soundFromText(soundText, rules).value();
    CHECK(voice.sound.controls.at("waveform") == ControlValue("voice"));
    CHECK(voice.sound.controls.at("width") == ControlValue(7.25));
    CHECK_FALSE(voice.report.keepOriginal());
    CHECK(withoutAppVersion(soundToText(voice.sound, rules).value()) == withoutAppVersion(soundText));
}

TEST_CASE("only a width of another wave makes a file newer than one with a pulse")
{
    const auto check = [](const Instrument& instrument, int soundVersion, int songVersion) {
        CHECK(has(soundToText(instrument, rules).value(), version(soundVersion)));
        Song asInstrument = test::songWithoutMasterEffects();
        asInstrument.instruments.push_back(instrument);
        Song asSaved = test::songWithoutMasterEffects();
        asSaved.savedSounds = {instrument};
        for (const Song& song : {asInstrument, asSaved})
            CHECK(has(songToText(song, rules).value(), version(songVersion)));
    };
    check(sound("pulse", 25), 1, 2);
    check(sound("pulse", 30), 2, 3);
    for (const std::string& wave : wavesWithOwnName) {
        CAPTURE(wave);
        check(sound(wave, 50), 1, 2);
        check(sound(wave, 30), 3, 4);
    }

    Song both = test::songWithoutMasterEffects();
    both.instruments = {sound("organ", 20), sound("pulse", 30)};
    CHECK(has(songToText(both, rules).value(), version(4)));
}

TEST_CASE("Hiss and Clap have no width: what the app remembers for them is not in a file")
{
    for (const std::string wave : {"hiss", "clap"}) {
        CAPTURE(wave);
        const std::string text = songToText(songOf(wave, 20), rules).value();
        CHECK(has(text, version(2)));
        CHECK_FALSE(has(text, "width\""));
        CHECK(settingOf(opened(text).song, "width") == ControlValue(50.0));
        CHECK(finishedSound(sound(wave, 20), rules).controls.at("width") == ControlValue(50.0));
        const std::string file = soundToText(sound(wave, 20), rules).value();
        CHECK(has(file, version(1)));
        CHECK(file == soundToText(sound(wave, 50), rules).value());
    }
}

TEST_CASE("when Crunch has no width any more, a file that has one plays it at 50%, without a message")
{
    SoundRules later = rules;
    std::erase(later.wavesWithWidth, "crunch");
    later.wavesWithoutWidth.push_back("crunch");
    REQUIRE_FALSE(findProblem(later));

    const std::string file = songToText(songOf("crunch", 20), rules).value();
    CHECK(has(file, "\"crunch_width\": 20.0"));
    const OpenedSong song = opened(file, later);
    CHECK(settingOf(song.song, "waveform") == ControlValue("crunch"));
    CHECK(settingOf(song.song, "width") == ControlValue(50.0));
    CHECK_FALSE(song.song.instruments[0].controls.contains("crunch_width"));
    CHECK_FALSE(song.report.newer);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(songToText(song.song, later).value() == songToText(songOf("crunch", 50), rules).value());
}

TEST_CASE("a release that knows only the width of a pulse, or none, opens such a song and loses nothing")
{
    for (const SoundRules& before : {test::rulesBeforeWaveWidth(), test::rulesBeforeWidth()}) {
        const bool knowsPulse = before.find("width") != nullptr;
        CAPTURE(knowsPulse);
        const std::string file = songToText(songOf("sine", 20), rules).value();
        OpenedSong there = opened(file, before);
        CHECK(there.report.newer);
        CHECK(there.report.keepOriginal()); // So Save asks for a new name.
        CHECK_FALSE(there.report.losesParts);
        CHECK(there.report.repairs.empty());
        CHECK(there.report.newerParts.kept() == std::vector<std::string>{"Instrument 1: sine_width"});
        CHECK(settingOf(there.song, "waveform") == ControlValue("sine"));
        if (knowsPulse)
            CHECK(settingOf(there.song, "width") == ControlValue(50.0));

        there.song.instruments[0].controls["cutoff"] = 987.5;
        const OpenedSong back = opened(songToText(there.song, before).value());
        CHECK(settingOf(back.song, "waveform") == ControlValue("sine"));
        CHECK(settingOf(back.song, "width") == ControlValue(20.0));
        CHECK(settingOf(back.song, "cutoff") == ControlValue(987.5));
        CHECK_FALSE(back.report.keepOriginal());

        // Whoever chooses another wave there hears it plain, so that is what it is here.
        for (const std::string chosen : {"triangle", "hiss", knowsPulse ? "pulse" : "square"}) {
            CAPTURE(chosen);
            there.song.instruments[0].controls["waveform"] = chosen;
            const OpenedSong other = opened(songToText(there.song, before).value());
            CHECK(settingOf(other.song, "waveform") == ControlValue(chosen == "square" ? "pulse" : chosen));
            CHECK(settingOf(other.song, "width") == ControlValue(50.0));
            CHECK_FALSE(other.song.instruments[0].controls.contains("sine_width"));
            CHECK_FALSE(other.report.keepOriginal());
            CHECK(has(songToText(other.song, rules).value(), version(2)));
        }
    }
}

TEST_CASE("only the name of the own wave counts, whatever else is beside it")
{
    CHECK(settingOf(openedSine("\"sine_width\": 20").song, "width") == ControlValue(20.0));
    CHECK(settingOf(openedSine("\"width\": 20").song, "width") == ControlValue(50.0));
    CHECK(settingOf(openedSine("\"sine_width\": 20, \"width\": 30").song, "width") == ControlValue(20.0));
    CHECK(settingOf(openedSine("\"saw_width\": 30, \"sine_width\": 20").song, "width") == ControlValue(20.0));
    CHECK(settingOf(openedSine("\"saw_width\": 30").song, "width") == ControlValue(50.0));
    CHECK(settingOf(openedSine("\"hiss_width\": 30").song, "width") == ControlValue(50.0));
    for (const char* unknown : {"pulse_width", "painted_width", "_width"}) {
        CAPTURE(unknown);
        const OpenedSong song = openedSine(std::string("\"") + unknown + "\": 20");
        CHECK(settingOf(song.song, "width") == ControlValue(50.0));
        CHECK(settingOf(song.song, unknown) == ControlValue(UnknownValue{"20"}));
        CHECK(song.report.newer);
    }
}

TEST_CASE("a damaged width of a wave is repaired")
{
    for (const auto& [width, expected] : std::vector<std::pair<std::string, double>>{
             {"80", 50}, {"2", 5}, {"\"wide\"", 50}, {"null", 50}, {"1e999", 50}}) {
        CAPTURE(width);
        const OpenedSong song = openedSine("\"sine_width\": " + width);
        CHECK(settingOf(song.song, "width") == ControlValue(expected));
        CHECK(song.report.repairs.kept() == std::vector<std::string>{"Instrument 1: sine_width"});
    }
}

TEST_CASE("a width that the wave does not use says nothing, however wrong it is")
{
    std::vector<std::string> waves{"pulse", "hiss", "clap"};
    waves.insert(waves.end(), wavesWithOwnName.begin(), wavesWithOwnName.end());
    for (const std::string& wave : waves) {
        const std::string song = songToText(songOf(wave, 50), rules).value();
        const std::string file = soundToText(sound(wave, 50), rules).value();
        const std::string inFile = "\"waveform\": \"" + (wave == "pulse" ? "square" : wave) + '"';
        for (const std::string name : {"width", "sine_width", "metal_width", "hiss_width", "clap_width"}) {
            const bool hasWidth = wave != "hiss" && wave != "clap";
            if (hasWidth && name == (wave == "pulse" ? "width" : wave + "_width"))
                continue;
            for (const std::string value : {"20", "50", "80", "-3", "1e999", "\"wide\"", "null", "[20]", "{\"a\": 1}"}) {
                CAPTURE(wave);
                CAPTURE(name);
                CAPTURE(value);
                const std::string setting = '"' + name + "\": " + value;
                const std::string before = setting + ", " + inFile;
                for (const std::string& both : {before, inFile + ", " + setting, setting + ", " + before}) {
                    const OpenedSong asSong = opened(with(song, inFile, both));
                    CHECK_FALSE(asSong.report.keepOriginal());
                    CHECK(songToText(asSong.song, rules).value() == song);
                    const OpenedSound asSound = soundFromText(with(file, inFile, both), rules).value();
                    CHECK_FALSE(asSound.report.keepOriginal());
                    CHECK(soundToText(asSound.sound, rules).value() == file);
                }
            }
        }
    }
}

TEST_CASE("the rules name only waves that there are, and only beside a setting for the width")
{
    SoundRules wrong = rules;
    wrong.wavesWithWidth.push_back("painted");
    CHECK(findProblem(wrong));
    SoundRules noWidth = test::rulesBeforeWidth();
    noWidth.wavesWithWidth = {"sine"};
    CHECK(findProblem(noWidth));
    CHECK_FALSE(findProblem(rules));
}
