#include "songfile/format/FileLimits.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;

namespace {

const SoundRules& rules = test::synthRules();

// The value of a setting starts at level 5 of a song.
constexpr int mostLevelsInASetting = deepestLevel - 4;

Song songWith(const UnknownValue& unknown)
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls["x"] = unknown;
    return song;
}

std::string songTextWith(const std::string& setting)
{
    const std::string text = test::sampleSong();
    return test::with(text, "\"waveform\": \"chime\"", "\"waveform\": \"chime\", \"later_steps\": " + setting);
}

std::string soundTextWith(const std::string& setting)
{
    const std::string text = test::versionOneFile("Sample.bit");
    return test::with(text, "\"waveform\": \"chime\"", "\"waveform\": \"chime\", \"later_steps\": " + setting);
}

std::string zeros(int count)
{
    std::string list = "[0";
    for (int added = 1; added < count; ++added)
        list += ",0";
    return list + "]";
}

template <typename Opened>
void checkTooBig(const Result<Opened>& result, const std::string& noun)
{
    REQUIRE_FALSE(result.ok());
    CHECK(result.error().kind == ErrorKind::refused);
    CHECK(result.error().message == "This " + noun + " is too big to open.");
}

} // namespace

TEST_CASE("unknown settings are measured to the byte")
{
    CHECK(checkSongFits(songWith(test::unknownSettingOf(mostUnknownBytes)), rules).ok());
    CHECK_FALSE(checkSongFits(songWith(test::unknownSettingOf(mostUnknownBytes + 1)), rules).ok());

    // Leaving the setting out makes the file shorter by exactly what was counted.
    const auto with = songToText(songWith(test::unknownSettingOf(5'000)), rules);
    const auto without = songToText(songWithFourPatterns(), rules);
    REQUIRE(with.ok());
    REQUIRE(without.ok());
    CHECK(with.value().size() - without.value().size() == 5'000);
}

TEST_CASE("a list takes 13 bytes for each number at its place in a song, also when it comes from a sound")
{
    // 20,162 zeros under the name later_steps take 262,141 bytes and one more takes 262,154. In a sound file, where
    // each takes 11 bytes, 23,000 of them take less than the limit, too.
    for (const int count : {20'162, 20'163, 23'000}) {
        CAPTURE(count);
        const auto song = songFromText(songTextWith(zeros(count)), rules);
        const auto sound = soundFromText(soundTextWith(zeros(count)), rules);
        CHECK(song.ok() == (count == 20'162));
        CHECK(sound.ok() == (count == 20'162));
    }
    checkTooBig(songFromText(songTextWith(zeros(23'000)), rules), "song");
    checkTooBig(soundFromText(soundTextWith(zeros(23'000)), rules), "sound");
}

TEST_CASE("a setting that is not JSON is refused before it gets into a file")
{
    for (const char* broken : {"[", "", "1,2", "0]", "{\"a\":}", "\"\xff\"", "\xef\xbb\xbf" "1"}) {
        CAPTURE(std::string(broken));
        const Song song = songWith({broken});
        for (const Error& error : {songToText(song, rules).error(), checkSongFits(song, rules).error(),
                                   soundToText(song.instruments[0], rules).error()}) {
            CHECK(error.kind == ErrorKind::refused);
            CHECK(error.message == "A setting of the sound \"" + song.instruments[0].name + "\" is damaged and cannot be saved.");
        }
    }
}

TEST_CASE("an unknown choice counts towards the limit too")
{
    Song song = makeNewSong();
    song.instruments[0].controls["waveform"] = std::string(mostUnknownBytes, 'a');
    CHECK_FALSE(checkSongFits(song, rules).ok());
    song.instruments[0].controls["waveform"] = std::string(mostUnknownBytes - 100, 'a');
    CHECK(checkSongFits(song, rules).ok());
}

TEST_CASE("a long text counts as a choice, but in the place of a number it is only repaired")
{
    const std::string text = test::sampleSong();
    const std::string longText = '"' + std::string(mostUnknownBytes, 'a') + '"';
    checkTooBig(songFromText(test::with(text, "\"waveform\": \"chime\"", "\"waveform\": " + longText), rules), "song");
    const auto repaired = songFromText(test::with(text, "\"attack\": 12.5", "\"attack\": " + longText), rules);
    REQUIRE(repaired.ok());
    CHECK(repaired.value().report.repairs.count() == 1);
}

TEST_CASE("a setting may fill the song to its 32nd level, also when it comes from a sound")
{
    CHECK(checkSongFits(songWith({test::nestedLists(mostLevelsInASetting)}), rules).ok());
    CHECK_FALSE(checkSongFits(songWith({test::nestedLists(mostLevelsInASetting + 1)}), rules).ok());

    const auto song = songFromText(songTextWith(test::nestedLists(mostLevelsInASetting)), rules);
    REQUIRE(song.ok());
    CHECK(song.value().song.instruments[0].controls.at("later_steps") ==
          ControlValue(UnknownValue{test::nestedLists(mostLevelsInASetting)}));
    CHECK(soundFromText(soundTextWith(test::nestedLists(mostLevelsInASetting)), rules).ok());
    checkTooBig(songFromText(songTextWith(test::nestedLists(mostLevelsInASetting + 1)), rules), "song");
    checkTooBig(soundFromText(soundTextWith(test::nestedLists(mostLevelsInASetting + 1)), rules), "sound");
}

TEST_CASE("a file nested thousands of levels deep is refused")
{
    for (const int levels : {deepestLevel + 1, 1'000, 100'000, 5'000'000}) {
        checkTooBig(songFromText("{\"a\":" + test::nestedLists(levels - 1) + "}", rules), "song");
        CHECK_FALSE(songFromText(test::nestedLists(levels), rules).ok());
        checkTooBig(songFromText(songTextWith(test::nestedLists(levels)), rules), "song");
        CHECK_FALSE(songFromText(std::string(static_cast<std::size_t>(levels), '['), rules).ok());
    }
}

TEST_CASE("every pattern and place that a song can have fits, and one more place does not")
{
    const std::string text = songToText(test::largestSong(false), rules).value();
    const auto song = songFromText(text, rules);
    REQUIRE(song.ok());
    CHECK(song.value().song.patterns.size() == mostPatterns);
    CHECK(song.value().song.order.size() == mostOrderEntries);
    CHECK(song.value().report.repairs.empty());
    checkTooBig(songFromText(test::with(text, "\"order\": [", "\"order\": [[0,null,null,null],"), rules), "song");
}

TEST_CASE("a pattern with a number above the highest is left out, and so is every place that names it")
{
    const std::string text = songToText(test::largestSong(false), rules).value();
    const std::string tooHigh = std::to_string(mostPatterns);
    const std::string pattern = "{\"number\":" + tooHigh + R"(,"cells":[{"track":1,"step":1,"type":"stop"}]},)";
    // These places do not count towards the limit either.
    const std::string more = test::with(text, "\"order\": [", "\"order\": [[" + tooHigh + ",null,null,null],[null," + tooHigh + ",null,null],");
    const auto song = songFromText(test::with(more, "\"patterns\": [", "\"patterns\": [" + pattern), rules);
    REQUIRE(song.ok());
    CHECK(song.value().song == songFromText(text, rules).value().song);
    CHECK(song.value().report.repairs.kept() ==
          std::vector<std::string>{"Left out: 2 positions that named no pattern",
                                   "Left out: 1 pattern without a valid number of its own"});
}

TEST_CASE("empty patterns that never play are left out")
{
    std::string many;
    for (int number = 20; number < mostPatterns; ++number)
        many += "{\"number\":" + std::to_string(number) + ",\"cells\":[]},";
    const std::string text = test::sampleSong();
    const auto song = songFromText(test::with(text, "\"patterns\": [", "\"patterns\": [" + many), rules);
    REQUIRE(song.ok());
    CHECK(song.value().song.patterns.size() == 3);
}

TEST_CASE("a file of more than 128 MB is refused, whatever it holds" * doctest::test_suite("slow") * doctest::skip())
{
    for (const std::string& mark : {std::string(), std::string("\xef\xbb\xbf")}) {
        CAPTURE(mark.size());
        std::string song = mark + test::sampleSong();
        song.append(largestFile - song.size(), ' ');
        CHECK(songFromText(song, rules).ok());
        checkTooBig(songFromText(song + ' ', rules), "song");

        std::string sound = mark + test::versionOneFile("Sample.bit");
        sound.append(largestFile - sound.size(), ' ');
        CHECK(soundFromText(sound, rules).ok());
        checkTooBig(soundFromText(sound + ' ', rules), "sound");
    }
}

TEST_CASE("the largest song opens, saves and opens again" * doctest::test_suite("slow") * doctest::skip())
{
    const Song song = test::largestSong(true);
    REQUIRE(findProblem(song) == std::nullopt);
    const auto text = songToText(song, rules);
    REQUIRE(text.ok());
    CHECK(text.value().size() < largestFile);
    const auto back = songFromText(text.value(), rules);
    REQUIRE(back.ok());
    CHECK(back.value().song == finishedSong(song, rules));
    CHECK(back.value().report.repairs.empty());
}

TEST_CASE("the song with the most values opens again, too" * doctest::test_suite("slow") * doctest::skip())
{
    // Nothing takes less room for each value and name than empty lists under empty names.
    const auto emptyLists = [](int count) {
        std::string lists = R"({"":[])";
        for (int added = 1; added < count; ++added)
            lists += R"(,"":[])";
        return UnknownValue{lists + "}"};
    };
    CHECK_FALSE(checkSongFits(songWith(emptyLists(14'563)), rules).ok());

    Song song = test::largestSong(false);
    for (auto* sounds : {&song.instruments, &song.savedSounds})
        for (Instrument& sound : *sounds)
            sound.controls["x"] = emptyLists(14'562);
    const auto text = songToText(song, rules);
    REQUIRE(text.ok());
    const auto back = songFromText(text.value(), rules);
    REQUIRE(back.ok());
    CHECK(back.value().song == finishedSong(song, rules));
}
