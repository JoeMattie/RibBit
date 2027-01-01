#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <clocale>
#include <limits>
#include <random>
#include <set>
#include <string>

using namespace iconsequence;

namespace {

std::string textOf(const Song& song)
{
    const auto text = songToText(song, test::synthRules());
    REQUIRE(text.ok());
    return text.value();
}

OpenedSong opened(std::string_view text)
{
    auto result = songFromText(text, test::synthRules());
    REQUIRE(result.ok());
    return std::move(result).value();
}

} // namespace

TEST_CASE("1,000 random songs come back with every value the same" * doctest::test_suite("slow") * doctest::skip())
{
    std::mt19937 random(20261223);
    for (int count = 0; count < 1'000; ++count) {
        CAPTURE(count);
        const Song song = test::randomSong(random);
        REQUIRE(findProblem(song) == std::nullopt);
        const Song finished = finishedSong(song, test::synthRules());
        const std::string text = textOf(song);
        const OpenedSong back = opened(text);
        REQUIRE(back.song == finished);
        REQUIRE(back.report.repairs.empty());
        REQUIRE(textOf(back.song) == text);
    }
}

TEST_CASE("a song with two instruments of the same sound opens without a problem, and each sound is one of its own")
{
    Song song = makeNewSong();
    Instrument second = song.instruments[0];
    second.sound = Identity();
    song.instruments.push_back(second);

    const std::string text = textOf(song);
    const OpenedSong back = opened(text);
    CHECK(back.report.repairs.empty());
    CHECK(findProblem(back.song) == std::nullopt);
    REQUIRE(back.song.instruments.size() == 2);
    CHECK(back.song.instruments[0] == back.song.instruments[1]);

    const OpenedSong again = opened(text);
    CHECK(again.song == back.song);
    std::set<Identity> sounds;
    for (const auto& instruments : {song.instruments, back.song.instruments, again.song.instruments})
        for (const Instrument& instrument : instruments)
            sounds.insert(instrument.sound);
    CHECK(sounds.size() == 6);
}

TEST_CASE("one sound file that is opened twice gives two sounds, which can stand in one song")
{
    const auto text = soundToText({.name = "Bass", .controls = {}}, test::synthRules());
    REQUIRE(text.ok());
    Song song = makeNewSong();
    for (int count = 0; count < 2; ++count) {
        const auto sound = soundFromText(text.value(), test::synthRules());
        REQUIRE(sound.ok());
        song.instruments.push_back(sound.value().sound);
    }
    CHECK(song.instruments[1] == song.instruments[2]);
    CHECK(findProblem(song) == std::nullopt);
}

TEST_CASE("only empty patterns that never play are left out")
{
    Song song = songWithFourPatterns(); // It has patterns 1 to 4.
    song.patterns[2].at({0, 0}) = Stop{};
    song.order = {Column::with(PatternId{1}), Column::with(PatternId{4}, 3)};

    const Song back = opened(textOf(song)).song;
    REQUIRE(back.patterns.size() == 3);
    CHECK(back.patterns[0].id == PatternId{1});
    CHECK(back.patterns[1] == song.patterns[2]);
    CHECK(back.patterns[2].id == PatternId{4});
    CHECK(back.order == song.order);
}

TEST_CASE("every setting comes back, even when the instrument in the app has none")
{
    const Song back = opened(textOf(makeNewSong())).song;
    CHECK(back.instruments[0].controls.size() == test::synthRules().settings.size());
    CHECK(back.instruments[0].controls.at("waveform") == ControlValue("pulse"));
}

TEST_CASE("the text does not depend on the language of the computer")
{
    std::mt19937 random(7);
    const Song song = test::randomSong(random);
    const std::string text = textOf(song);
    for (const char* language : {"de_DE.UTF-8", "German_Germany.1252", "fr_FR.UTF-8"}) {
        if (!std::setlocale(LC_ALL, language))
            continue;
        CHECK(textOf(song) == text);
        CHECK(opened(text).song == finishedSong(song, test::synthRules()));
    }
    std::setlocale(LC_ALL, "C");
}

TEST_CASE("numbers come back exactly")
{
    Song song = makeNewSong();
    const double tiny = std::numeric_limits<double>::denorm_min();
    for (const double value : {0.1, 1.0 / 3.0, 20.000000000000004, 99.99999999999999, 1e-300, 100.0, tiny, -tiny}) {
        CAPTURE(value);
        song.instruments[0].controls["pan"] = value;
        CHECK(opened(textOf(song)).song.instruments[0].controls.at("pan") == ControlValue(value));
    }
}

TEST_CASE("a song in the app can always be saved, whatever its settings hold")
{
    Song song = makeNewSong();
    song.instruments[0].controls = {
        {"cutoff", 1e300}, {"tune", 2.5}, {"attack", "not a number"}, {"waveform", 3.0}, {"pan", UnknownValue{"[]"}}};
    const OpenedSong back = opened(textOf(song));
    CHECK(back.report.repairs.empty());
    CHECK(back.song == finishedSong(song, test::synthRules()));
    CHECK(back.song.instruments[0].controls.at("cutoff") == ControlValue(18'000.0));
    CHECK(back.song.instruments[0].controls.at("tune") == ControlValue(3.0));
    CHECK(back.song.instruments[0].controls.at("attack") == ControlValue(1.0));
    CHECK(back.song.instruments[0].controls.at("waveform") == ControlValue("pulse"));
}

TEST_CASE("bytes that are not UTF-8 are replaced, so that the song can still be saved")
{
    Song song = makeNewSong();
    song.name = "a\xff" "b\xc3";
    song.author = "\xed\xa0\x80"; // half of a UTF-16 pair
    song.comment = std::string(1'000, '\x80') + "end";
    song.instruments[0].name = "\xf0\x9f\x8e";
    const Song back = opened(textOf(song)).song;
    CHECK(back == finishedSong(song, test::synthRules()));
    CHECK(back.name == "a\xef\xbf\xbd" "b\xef\xbf\xbd");
    CHECK(back.author == "\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd");
    CHECK(findProblem(back) == std::nullopt);
}

TEST_CASE("a song that is not sound is not written")
{
    Song song = songWithFourPatterns();
    song.order.clear();
    CHECK(songToText(song, test::synthRules()).error().kind == ErrorKind::refused);

    song = songWithFourPatterns();
    song.patterns[3].id = patternWithNumber(mostPatterns);
    song.order[0].at(3) = song.patterns[3].id;
    CHECK(songToText(song, test::synthRules()).error().kind == ErrorKind::refused);
}

TEST_CASE("sounds come back with every value the same, and keep what a newer app wrote")
{
    std::mt19937 random(5);
    for (int count = 0; count < 200; ++count) {
        CAPTURE(count);
        for (Instrument sound : test::randomSong(random).instruments) {
            sound.colour.reset(); // It belongs to the song, not to the sound.
            const auto text = soundToText(sound, test::synthRules());
            REQUIRE(text.ok());
            const auto back = soundFromText(text.value(), test::synthRules());
            REQUIRE(back.ok());
            REQUIRE(back.value().sound == finishedSound(sound, test::synthRules()));
            REQUIRE(back.value().report.repairs.empty());
        }
    }
}

TEST_CASE("note offsets reopen on the same track and step, including the last step")
{
    Song song = songWithFourPatterns();
    auto& cell = song.patterns.back().at({tracksInPattern - 1, stepCount - 1});
    cell = Note{};
    const auto plain = textOf(song);
    CHECK(plain.find("\"offset24\"") == std::string::npos);
    CHECK(plain.find("\"formatVersion\": 36,") == std::string::npos);
    CHECK(plain.find("\"oldestReader\": 2,") != std::string::npos);
    for (const int parts : NoteOffset::choices) {
        CAPTURE(parts);
        std::get<Note>(cell).offset = NoteOffset{parts};
        const auto text = textOf(song);
        if (parts != 0) {
            CHECK(text.find("\"formatVersion\": 36,") != std::string::npos);
            CHECK(text.find("\"oldestReader\": 36,") != std::string::npos);
        }
        const auto back = opened(text);
        CHECK_FALSE(back.report.keepOriginal());
        CHECK(back.song.patterns == song.patterns);
        CHECK(textOf(back.song) == text);
    }
    std::get<Note>(cell).offset = NoteOffset{};
    CHECK(textOf(song) == plain);
}

TEST_CASE("a damaged note offset leaves the original note on the grid")
{
    Song song = songWithFourPatterns();
    song.patterns.front().at({0, 2}) = Note{.offset = NoteOffset{8}};
    const auto text = textOf(song);
    REQUIRE(text.find("\"offset24\": 8") != std::string::npos);
    for (const auto* bad : {"-1", "4", "8.1", "24", "null"}) {
        CAPTURE(bad);
        const auto back = opened(test::with(text, "\"offset24\": 8", std::string{"\"offset24\": "} + bad));
        CHECK_FALSE(back.report.repairs.empty());
        CHECK(back.song.patterns.front().at({0, 2}) == Slot{Note{}});
    }
}
