// The volume, MUTE and SOLO of four tracks together in the song file.

#include "songfile/format/FileKind.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::with;
using test::withoutAppVersion;

namespace {

const SoundRules& rules = test::synthRules();
using Lines = std::vector<std::string>;
using Groups = std::array<TrackGroupSettings, rowCount>;

const Groups inTheFile{{{}, {.volume = Volume{37}, .mute = true}, {.volume = Volume{0}, .solo = true},
    {.volume = Volume{99}, .mute = true, .solo = true}}};

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

OpenedSong opened(const std::string& text)
{
    auto song = songFromText(text, rules);
    REQUIRE(song.ok());
    return std::move(song).value();
}

std::string textOfSong(const Song& song)
{
    return songToText(song, rules).value();
}

} // namespace

TEST_CASE("a song with volumes of four tracks opens, and is written back as it is")
{
    const std::string text = test::songWithTrackGroups();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    Song expected = opened(test::sampleSong()).song;
    expected.trackGroups = inTheFile;
    CHECK(song.song == expected);
}

TEST_CASE("only a song that uses the volumes of four tracks gets their number, and all others are written as before")
{
    const Song before = opened(test::sampleSong()).song;
    CHECK(before.trackGroups == Groups{});
    CHECK(before.trackGroups[0] == TrackGroupSettings{.volume = Volume{100}});
    CHECK(withoutAppVersion(textOfSong(before)) == withoutAppVersion(test::sampleSong()));

    const std::vector<TrackGroupSettings> changes{{.volume = Volume{99}}, {.mute = true}, {.solo = true}};
    for (const TrackGroupSettings& change : changes)
        for (std::size_t row = 0; row < rowCount; ++row) {
            CAPTURE(row);
            Song song = before;
            song.trackGroups[row] = change;
            const std::string text = textOfSong(song);
            CHECK(has(text, "\"formatVersion\": " + std::to_string(trackGroupsVersion) + ","));
            CHECK(has(text, "\"oldestReader\": 2,"));
            const OpenedSong again = opened(text);
            CHECK_FALSE(again.report.keepOriginal());
            CHECK(again.song == song);
        }
}

TEST_CASE("volumes of four tracks that another program has written wrong are repaired")
{
    const std::string text = test::songWithTrackGroups();
    const auto check = [](const std::string& wrong, const Groups& groups, const Lines& repairs) {
        const OpenedSong song = opened(wrong);
        CHECK(song.song.trackGroups == groups);
        CHECK(song.report.repairs.kept() == repairs);
    };
    const std::string second = R"("volume": 37,
      "mute": true,
      "solo": false
    })";

    Groups expected = inTheFile;
    expected[1] = {.volume = Volume{100}};
    check(with(text, second, R"("volume": 370,
      "mute": 1,
      "solo": false
    })"),
        expected, {"Tracks 5 to 8: volume, mute"});
    CHECK(opened(with(text, second, R"("solo": false
    })")).song.trackGroups
        == expected);

    check(with(text, "{\n      " + second, "5"), {inTheFile[0], {}, inTheFile[2], inTheFile[3]},
        {"Tracks 5 to 8: all of it"});

    check(with(text, second, second + ", {\"volume\": 50, \"mute\": false, \"solo\": false}"),
        {inTheFile[0], inTheFile[1], {.volume = Volume{50}}, inTheFile[2]}, {"The file: trackGroups"});
    check(with(text, R"(    {
      "volume": 37,
      "mute": true,
      "solo": false
    },
)",
              ""),
        {inTheFile[0], inTheFile[2], inTheFile[3], {}}, {"The file: trackGroups"});
    check(with(test::sampleSong(), "  \"master\": {", "  \"trackGroups\": 5,\n  \"master\": {"), {},
        {"The file: trackGroups"});
}

TEST_CASE("a file with the number of the volumes of four tracks need not have any")
{
    const std::string number = "\"formatVersion\": ";
    const std::string text = with(test::sampleSong(), number + "2", number + std::to_string(trackGroupsVersion));
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(song.song.trackGroups == Groups{});
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(test::sampleSong()));
}
