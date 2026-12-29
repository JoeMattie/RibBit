// Drawn waves in the files.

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

namespace {

const SoundRules& rules = test::synthRules();
const DrawnWave hills{"Two hills", {0, 5'000, 10'000, -1, 8'000, -10'000, 0}};
using Lines = std::vector<std::string>;

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::string version(int number)
{
    return "\"formatVersion\": " + std::to_string(number) + ',';
}

OpenedSound opened(const std::string& text, const SoundRules& known = rules)
{
    auto sound = soundFromText(text, known);
    REQUIRE(sound.ok());
    return std::move(sound).value();
}

OpenedSong openedSong(const std::string& text, const SoundRules& known = rules)
{
    auto song = songFromText(text, known);
    REQUIRE(song.ok());
    return std::move(song).value();
}

std::string textOf(const Instrument& sound, const SoundRules& known = rules)
{
    return soundToText(sound, known).value();
}

Instrument soundWith(const DrawnWave& wave, const std::string& waveform = "drawn")
{
    return {.name = "Test", .controls = {{"waveform", waveform}, {"drawn_wave", wave}}};
}

DrawnWave longestWave(std::int16_t point)
{
    return {std::string(DrawnWave::longestName, '"'), std::vector<std::int16_t>(DrawnWave::mostPoints, point)};
}

/// A sound file that has this among the settings.
std::string fileWith(const std::string& settings)
{
    const std::string plain = textOf({.name = "Test", .controls = {{"waveform", "saw"}}});
    return with(plain, "\"waveform\": \"saw\"", settings);
}

} // namespace

TEST_CASE("the sample files with drawn waves open with every point, and are written back as they are")
{
    const std::string soundText = test::fileWithDrawnWaves("Sample.bit");
    const OpenedSound sound = opened(soundText);
    CHECK_FALSE(sound.report.keepOriginal());
    CHECK(withoutAppVersion(textOf(sound.sound)) == withoutAppVersion(soundText));

    const auto& first = sound.sound.controls;
    CHECK(first.at("waveform") == ControlValue("drawn"));
    CHECK(first.at("width") == ControlValue(31.5));
    CHECK(first.at("drawn_wave")
          == ControlValue(DrawnWave{"Two hills \"\u00e9\"", {0, 2'500, 10'000, -1, 333, 8'000, -10'000, -9'999, 0}}));
    const auto& second = sound.sound.otherOscillators[0];
    CHECK(second.at("waveform") == ControlValue("saw"));
    CHECK(second.at("width") == ControlValue(20.5));
    CHECK(second.at("drawn_wave") == ControlValue(DrawnWave{"", {10'000, -10'000}}));

    const std::string text = test::fileWithDrawnWaves("Sample.rib");
    const OpenedSong song = openedSong(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(songToText(song.song, rules).value()) == withoutAppVersion(text));
    CHECK(song.song.instruments[0].controls == first);
    CHECK(song.song.instruments[0].otherOscillators == sound.sound.otherOscillators);
}

TEST_CASE("only a sound that has a drawn wave makes a file newer")
{
    const auto check = [](const Instrument& sound, int soundVersion, int songVersion) {
        CHECK(has(textOf(sound), version(soundVersion)));
        Song song = test::songWithoutMasterEffects();
        song.savedSounds = {sound};
        CHECK(has(songToText(song, rules).value(), version(songVersion)));
        song.savedSounds.clear();
        song.instruments[0] = sound;
        CHECK(has(songToText(song, rules).value(), version(songVersion)));
    };
    const Instrument plain{.name = "Test", .controls = {{"waveform", "saw"}}};
    check(plain, 1, 2);
    CHECK_FALSE(has(textOf(plain), "drawn"));

    check(soundWith(hills), 5, 8);
    check(soundWith(hills, "saw"), 5, 8);
    Instrument second = plain;
    second.otherOscillators[2] = {{"drawn_wave", hills}};
    check(second, 5, 8);
}

TEST_CASE("a sound that only the list of saved sounds has keeps the drawn waves of oscillators 1 and 2")
{
    const DrawnWave steps{"Steps", {-10'000, -10'000, 10'000}};
    Instrument sound = soundWith(hills);
    sound.otherOscillators[0] = soundWith(steps).controls;
    Song song = makeNewSong();
    song.savedSounds = {sound};
    const std::string text = songToText(song, rules).value();
    const OpenedSong back = openedSong(text);
    CHECK_FALSE(back.report.keepOriginal());
    REQUIRE(back.song.savedSounds.size() == 1);
    CHECK(settingsOf(back.song.savedSounds[0], 0).at("drawn_wave") == ControlValue(hills));
    CHECK(settingsOf(back.song.savedSounds[0], 1).at("drawn_wave") == ControlValue(steps));
    CHECK(songToText(back.song, rules).value() == text);
}

TEST_CASE("the longest and the shortest wave come back in each oscillator, and an older release has room for them")
{
    for (const DrawnWave& wave : {longestWave(-DrawnWave::highest), longestWave(DrawnWave::highest),
                                  DrawnWave{"", {-3, 4}}, DrawnWave{"Flat", {0, 0, 0}}}) {
        Instrument sound = soundWith(wave);
        sound.otherOscillators.fill(sound.controls);
        const OpenedSound back = opened(textOf(sound));
        CHECK(back.sound == finishedSound(sound, rules));
        CHECK_FALSE(back.report.keepOriginal());
        for (std::size_t index = 0; index < mostOscillators; ++index)
            CHECK(settingsOf(back.sound, index).at("drawn_wave") == ControlValue(wave));

        CHECK(soundFromText(textOf(sound), test::rulesBeforeDrawnWaves()).ok());
    }
}

TEST_CASE("a release that does not know drawn waves says that the file is newer, and keeps them")
{
    const SoundRules before = test::rulesBeforeDrawnWaves();
    for (const char* wave : {"drawn", "saw"}) {
        CAPTURE(wave);
        Instrument sound = soundWith(hills, wave);
        sound.controls["width"] = 20.0;
        const std::string text = textOf(sound);
        const OpenedSound old = opened(with(text, version(5), version(1)), before);
        CHECK(old.report.newer);
        CHECK(old.report.keepOriginal());
        CHECK_FALSE(old.report.losesParts);
        const std::string written = textOf(old.sound, before);
        CHECK(opened(written).sound == opened(text).sound);
        CHECK_FALSE(opened(written).report.keepOriginal());
    }
    const OpenedSong song = openedSong(test::fileWithDrawnWaves("Sample.rib"), before);
    CHECK(song.report.newer);
    CHECK_FALSE(song.report.losesParts);
    const std::string written = songToText(song.song, before).value();
    CHECK(withoutAppVersion(with(written, version(songFile.oscillatorVersion), version(songFile.drawnWaveVersion)))
          == withoutAppVersion(test::fileWithDrawnWaves("Sample.rib")));
}

TEST_CASE("a drawn wave that is not as this version writes it is kept as it is, and the message says newer")
{
    for (const char* wave :
         {"[0, 5]", "null", "\"hills\"", R"({"name": "A"})", R"({"points": [0, 5]})", R"({"name": 1, "points": [0, 5]})",
          R"({"name": "A", "points": [0]})", R"({"name": "A", "points": [0, 0.5]})", R"({"name": "A", "points": [0, "5"]})",
          R"({"name": "A", "points": [0, 10001]})", R"({"name": "A", "points": [-1e300, 5]})",
          R"({"name": "A", "points": {"a": 0, "b": 5}})", R"({"name": "A", "points": [0, 5], "smooth": true})",
          R"({"name": "A", "name": "B"})",
          R"({"name": "12345678901234567890123456789012345678901", "points": [0, 5]})"}) {
        CAPTURE(wave);
        const OpenedSound sound = opened(fileWith("\"drawn_wave\": " + std::string(wave) + ", \"waveform\": \"drawn\""));
        CHECK(sound.report.newerParts.kept() == Lines{"The sound: drawn_wave"});
        CHECK(sound.report.repairs.empty());
        CHECK_FALSE(sound.report.losesParts);
        CHECK(std::holds_alternative<UnknownValue>(sound.sound.controls.at("drawn_wave")));
        CHECK(sound.sound.controls.at("waveform") == ControlValue("drawn"));
        CHECK(opened(textOf(sound.sound)).sound == sound.sound);
    }
    // One point more than there can be.
    std::string points = "[0";
    for (std::size_t count = 0; count < DrawnWave::mostPoints; ++count)
        points += ",1";
    CHECK(opened(fileWith("\"drawn_wave\": {\"name\": \"A\", \"points\": " + points + "]}")).report.newer);
}

TEST_CASE("a sound that chooses its drawn wave and has none gets the usual wave")
{
    const OpenedSound sound = opened(fileWith("\"waveform\": \"drawn\""));
    CHECK(sound.report.repairs.kept() == Lines{"The sound: waveform"});
    CHECK(sound.sound.controls.at("waveform") == ControlValue("pulse"));
    const Instrument inApp{.name = "Test", .controls = {{"waveform", "drawn"}}};
    CHECK(opened(textOf(inApp)).sound == finishedSound(inApp, rules));
    CHECK_FALSE(opened(textOf(inApp)).report.keepOriginal());
}

TEST_CASE("a song with a drawn wave that no file can hold is refused")
{
    const auto problemWith = [](const DrawnWave& wave) {
        Song song = makeNewSong();
        song.instruments[0] = soundWith(wave);
        return findProblem(song).has_value();
    };
    CHECK_FALSE(problemWith(hills));
    CHECK(problemWith({"One", {1}}));
    CHECK(problemWith({"High", {0, 10'001}}));
    CHECK(problemWith({"Low", {0, -10'001}}));
    CHECK(problemWith({std::string(41, 'a'), {0, 1}}));
    CHECK(problemWith({"Long", std::vector<std::int16_t>(1'025)}));
}
