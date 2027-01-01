// The volume, MUTE and SOLO of four tracks together in the song file.

#include "songfile/format/FileKind.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <utility>
#include <variant>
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

namespace {

/// As in the file, and the second four tracks have two effects.
const std::string filterAndMaximizer = R"("volume": 37,
      "mute": true,
      "solo": false,
      "effects": [
        {
          "place": 1,
          "kind": "filter",
          "on": false,
          "settings": {
            "type": "low",
            "cutoff": 1234,
            "resonance": 56
          }
        },
        {
          "place": 4,
          "kind": "maximizer",
          "settings": {
            "loudness": 9.5,
            "ceiling": -3.0,
            "release_ms": 234
          }
        }
      ])";

std::string numbered(int version)
{
    return "\"formatVersion\": " + std::to_string(version) + ",";
}

std::string songWithGroupEffects()
{
    const std::string text =
        with(test::songWithTrackGroups(), numbered(trackGroupsVersion), numbered(groupEffectsVersion));
    return with(text, R"("volume": 37,
      "mute": true,
      "solo": false)",
        filterAndMaximizer);
}

} // namespace

TEST_CASE("a song with effects for four tracks together opens, and is written back as it is")
{
    const std::string text = songWithGroupEffects();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));
    Groups expected = inTheFile;
    expected[1].effects = {
        TrackFilter{.cutoff = Cutoff{1234}, .resonance = Resonance{56}, .isOn = false}, NoEffect{}, NoEffect{},
        Maximizer{MaximizerLoudness{19}, MaximizerCeiling{-6}, MaximizerRelease{234}}};
    CHECK(song.song.trackGroups == expected);
}

TEST_CASE("only a song with an effect for four tracks gets the number for it, and without it the file is as before")
{
    CHECK(groupEffectsVersion > trackGroupsVersion);
    CHECK(songFile.version >= groupEffectsVersion);
    const Song before = opened(test::sampleSong()).song;
    for (std::size_t row = 0; row < rowCount; ++row) {
        CAPTURE(row);
        Song song = before;
        song.trackGroups[row].effects[2] = Compressor{.isOn = false};
        const std::string text = textOfSong(song);
        CHECK(has(text, numbered(groupEffectsVersion)));
        CHECK(has(text, "\"oldestReader\": 2,"));
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(again.song == song);
        song.trackGroups[row].effects[2] = NoEffect{};
        CHECK(textOfSong(song) == textOfSong(before));
    }
}

TEST_CASE("an effect of a later version leaves its place for four tracks empty, and the file stays as it is")
{
    const std::string later =
        with(songWithGroupEffects(), numbered(groupEffectsVersion), numbered(songFile.version + 1));
    const OpenedSong song = opened(with(later, "\"kind\": \"filter\"", "\"kind\": \"shimmer\""));
    GroupPlaces expected = opened(later).song.trackGroups[1].effects;
    expected[0] = NoEffect{};
    CHECK(song.song.trackGroups[1].effects == expected);
    CHECK(song.report.losesParts);
    CHECK(song.report.keepOriginal());
    CHECK(song.report.newerParts.kept() == Lines{"Tracks 5 to 8 FX 1: shimmer"});
}

TEST_CASE("effects for four tracks that another program has written wrong are repaired")
{
    const std::string text = songWithGroupEffects();
    const GroupPlaces good = opened(text).song.trackGroups[1].effects;
    const OpenedSong place = opened(with(text, "\"place\": 4", "\"place\": 9"));
    CHECK(place.song.trackGroups[1].effects == GroupPlaces{good[0]});
    CHECK(place.report.keepOriginal());
    const OpenedSong setting = opened(with(text, "\"cutoff\": 1234", "\"cutoff\": 0"));
    CHECK(std::get<TrackFilter>(setting.song.trackGroups[1].effects[0]).cutoff == Cutoff{Cutoff::lowest});
    CHECK(setting.report.repairs.kept() == Lines{"Tracks 5 to 8 FX 1: cutoff"});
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

TEST_CASE("all four groups keep eight distinct effects when a song reopens")
{
    Song song = opened(test::sampleSong()).song;
    int repeats = 0;
    for (auto& group : song.trackGroups) {
        REQUIRE(group.effects.size() == 8);
        for (auto& effect : group.effects)
            effect = Delay{.repeats = Repeats{++repeats}};
    }
    CHECK(has(textOfSong(song), numbered(34)));
    song.patterns.front().automation[{0, 0}] = {
        .changes = {{"group.4.effect.5.delay.repeats", 70.0}, {"own_group.effect.8.delay.repeats", 80.0}}};
    const auto again = opened(textOfSong(song));
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
}

TEST_CASE("songs need reader 34 only when an effect or automation uses an extra group place")
{
    Song song = opened(test::sampleSong()).song;
    song.trackGroups[3].effects[3] = Stutter{};
    const auto before = textOfSong(song);
    CHECK(has(before, numbered(33)));
    CHECK(has(before, "\"oldestReader\": 2,"));
    CHECK(textOfSong(opened(before).song) == before);

    SUBCASE("an effect") { song.trackGroups[3].effects[4] = Gate{}; }
    SUBCASE("an absolute change") {
        song.patterns.front().automation[{0, 0}].changes["group.4.effect.8.gate.mix"] = 32.0;
    }
    SUBCASE("a change relative to the pattern") {
        song.patterns.front().automation[{0, 0}].changes["own_group.effect.5.gate.mix"] = 32.0;
    }
    const auto text = textOfSong(song);
    CHECK(has(text, numbered(34)));
    CHECK(has(text, "\"oldestReader\": 34,"));
    CHECK(opened(text).song == song);
}
