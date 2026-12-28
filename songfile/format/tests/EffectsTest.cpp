// The rack of effects in the song file.

#include "songfile/format/FileKind.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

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

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::string numbered(int version)
{
    return "\"formatVersion\": " + std::to_string(version);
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

TEST_CASE("the sample song with effects opens, and is written back as it is")
{
    const std::string text = test::songWithEffects();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));

    Song expected = opened(test::sampleSong()).song;
    expected.tracks[0].sends[0] = Volume{100};
    expected.tracks[0].sends[7] = Volume{35};
    expected.tracks[11].sends[0] = Volume{7};
    expected.effects.fill(NoEffect{});
    expected.effects[0] = Delay{EchoSteps{1}, EchoSteps{16}, Repeats{90}, HighCut{200}, Volume{100}};
    expected.effects[7] = Delay{EchoSteps{6}, EchoSteps{4}, Repeats{45}, HighCut{12345}, Volume{61}, false};
    CHECK(song.song == expected);
}

TEST_CASE("the usual effects have the values that all songs without a word about them were saved with")
{
    EffectPlaces always; // Never to be changed, or old songs would sound different.
    always[0] = Delay{EchoSteps{2}, EchoSteps{3}, Repeats{30}, HighCut{4000}, Volume{70}, true};
    CHECK(usualEffects() == always);
    CHECK(opened(test::sampleSong()).song.effects == always);
    CHECK(TrackSettings{}.sends == noSends);
}

TEST_CASE("a song that goes back to the usual effects and sends nothing is written as before")
{
    const Song before = opened(test::sampleSong()).song;
    Song song = opened(test::songWithEffects()).song;
    song.effects = usualEffects();
    for (TrackSettings& track : song.tracks)
        track.sends = noSends;
    CHECK(textOfSong(song) == textOfSong(before));
}

TEST_CASE("only a song that uses the effects gets the new number, so older releases open all others without a message")
{
    const Song before = opened(test::sampleSong()).song;
    CHECK(before.effects == usualEffects());
    CHECK(has(textOfSong(before), "\"formatVersion\": 2,"));
    CHECK_FALSE(has(textOfSong(before), "effects"));
    CHECK_FALSE(has(textOfSong(before), "sends"));

    Song song = before;
    SUBCASE("a send") { song.tracks[15].sends[0] = Volume{1}; }
    SUBCASE("a setting") { song.effects[0] = Delay{.repeats = Repeats{31}}; }
    SUBCASE("an effect that is off") { song.effects[0] = Delay{.isOn = false}; }
    SUBCASE("an effect that is taken out") { song.effects[0] = NoEffect{}; }
    SUBCASE("another effect") { song.effects[3] = Delay{}; }
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(effectsVersion) + ","));
    CHECK(has(text, "\"oldestReader\": 2,"));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
}

TEST_CASE("effects and a drawn wave in one song both come back, and it gets the newer number of the two")
{
    const Song drawn = opened(test::fileWithDrawnWaves("Sample.rib")).song;
    CHECK(has(textOfSong(drawn), numbered(songFile.drawnWaveVersion) + ","));

    Song song = drawn;
    song.tracks[2].sends[1] = Volume{55};
    song.effects[1] = Delay{.left = EchoSteps{5}, .repeats = Repeats{60}};
    const std::string text = textOfSong(song);
    CHECK(has(text, numbered(effectsVersion) + ","));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
    CHECK(again.song.instruments[0].controls.at("drawn_wave") == drawn.instruments[0].controls.at("drawn_wave"));
}

TEST_CASE("an effect of a later version leaves its place empty, and the person is told")
{
    const std::string known = with(test::songWithEffects(), numbered(effectsVersion), numbered(99));
    const std::string kindOfLast = "\"place\": 8,\n      \"kind\": ";
    const OpenedSong song = opened(with(known, kindOfLast + "\"delay\"", kindOfLast + "\"reverb\""));
    CHECK(song.song.effects[7] == Effect{NoEffect{}});
    CHECK(song.song.tracks[0].sends[7] == Volume{35});
    CHECK(song.report.newer);
    CHECK(song.report.losesParts);
    CHECK(song.report.repairs.empty());
    CHECK(song.report.newerParts.kept() == Lines{"FX 8: reverb"});

    const OpenedSong setting = opened(with(known, "\"repeats\": 45,", "\"repeats\": 45, \"timeInMs\": 300,"));
    CHECK(std::get<Delay>(setting.song.effects[7]).repeats == Repeats{45});
    CHECK(setting.report.newerParts.kept() == Lines{"FX 8: timeInMs"});
}

TEST_CASE("effects that another program has written wrong are repaired")
{
    const std::string text = test::songWithEffects();
    const auto repairsOf = [](const OpenedSong& song) { return song.report.repairs.kept(); };

    const OpenedSong amounts =
        opened(with(text, "        100,\n        0,\n        0,", "        101,\n        \"loud\",\n        2.4,"));
    CHECK(amounts.song.tracks[0].sends[0] == Volume{100});
    CHECK(amounts.song.tracks[0].sends[1] == Volume{0});
    CHECK(amounts.song.tracks[0].sends[2] == Volume{2});
    CHECK(amounts.song.tracks[0].sends[7] == Volume{35});
    CHECK(repairsOf(amounts) == Lines{"Track 1: sends"});

    const OpenedSong tooFew = opened(with(text, "        0,\n        35\n", "        0\n"));
    CHECK(tooFew.song.tracks[0].sends[0] == Volume{100});
    CHECK(tooFew.song.tracks[0].sends[7] == Volume{0});
    CHECK(repairsOf(tooFew) == Lines{"Track 1: sends"});

    const OpenedSong tooMany = opened(with(text, "        0,\n        35\n", "        0,\n        35,\n        50\n"));
    CHECK(tooMany.song.tracks[0].sends == opened(text).song.tracks[0].sends);
    CHECK(repairsOf(tooMany) == Lines{"Track 1: sends"});

    const OpenedSong settings = opened(with(text, "\"left\": 6", "\"left\": 0"));
    CHECK(std::get<Delay>(settings.song.effects[7]).left == EchoSteps{1});
    CHECK(repairsOf(settings) == Lines{"FX 8: left"});

    const OpenedSong places = opened(with(text, "\"place\": 8", "\"place\": 1"));
    CHECK(std::get<Delay>(places.song.effects[0]).repeats == Repeats{90});
    CHECK(places.song.effects[7] == Effect{NoEffect{}});
    CHECK(repairsOf(places) == Lines{"Left out: 1 effect without a valid place of its own"});

    const OpenedSong switched = opened(with(text, "\"on\": false", "\"on\": 0"));
    CHECK(std::get<Delay>(switched.song.effects[7]).isOn);
    CHECK(repairsOf(switched) == Lines{"FX 8: on"});

    const std::string kindOfLast = "\"place\": 8,\n      \"kind\": ";
    const OpenedSong kind = opened(with(text, kindOfLast + "\"delay\"", kindOfLast + "3"));
    CHECK(kind.song.effects[7] == Effect{NoEffect{}});
    CHECK(repairsOf(kind) == Lines{"FX 8: kind"});

    const OpenedSong noList = opened(with(test::sampleSong(), "  \"master\": {", "  \"effects\": 5,\n  \"master\": {"));
    CHECK(noList.song.effects == usualEffects());
    CHECK(repairsOf(noList) == Lines{"The file: effects"});
}
