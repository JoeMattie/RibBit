#include "songfile/format/FileKind.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;
using test::with;
using test::withoutAppVersion;
using Place = SoundOrigin::Place;

// Which kept sound an instrument belongs to, as the file says it.

namespace {

const SoundRules& rules = test::synthRules();

OpenedSong opened(const std::string& text)
{
    auto song = songFromText(text, rules);
    REQUIRE(song.ok());
    return std::move(song).value();
}

std::string textOf(const Song& song)
{
    const auto text = songToText(song, rules);
    REQUIRE(text.ok());
    return text.value();
}

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::string numbered(int version)
{
    return "\"formatVersion\": " + std::to_string(version) + ",";
}

SoundOrigin origin(const Instrument& instrument, Place place, const std::string& name = {})
{
    return {.sound = instrument.sound, .origin = instrument.origin, .place = place, .name = name};
}

/// Such as "own Snare".
std::string originIn(const Song& song, std::size_t index)
{
    const SoundOrigin found = song.originOf(song.instruments.at(index));
    switch (found.place) {
    case Place::unknown: return "unknown" + found.name;
    case Place::none: return "none" + found.name;
    case Place::own: return "own " + found.name;
    case Place::song: return "song " + found.name;
    }
    return {};
}

/// The sample song, whose first four instruments belong to: an own sound, one of the song, none, and nobody knows.
Song songWithAllPlaces()
{
    Song song = opened(test::sampleSong()).song;
    while (song.instruments.size() < 4)
        song.instruments.push_back({.name = "More"});
    song.origins = std::vector{origin(song.instruments[0], Place::own, "Snare \"9\""),
        origin(song.instruments[1], Place::song, "Zap"), origin(song.instruments[2], Place::none)};
    return song;
}

} // namespace

TEST_CASE("the file says which kept sound each instrument belongs to, and that nobody knows it of one")
{
    const std::string text = textOf(songWithAllPlaces());
    CHECK(has(text, numbered(22)));
    CHECK(has(text, "\"oldestReader\": 2,"));
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(originIn(song.song, 0) == "own Snare \"9\"");
    CHECK(originIn(song.song, 1) == "song Zap");
    CHECK(originIn(song.song, 2) == "none");
    CHECK(originIn(song.song, 3) == "unknown");
    CHECK(withoutAppVersion(textOf(song.song)) == withoutAppVersion(text));
}

TEST_CASE("a song in which no instrument belongs to a kept sound is written as before the files had this")
{
    CHECK(songFile.version >= soundOriginVersion);
    for (const std::string& before : {test::sampleSong(), test::songWithPumper(), test::songWithSavedSound()}) {
        Song song = opened(before).song;
        CHECK(originIn(song, 0) == "unknown");
        CHECK(withoutAppVersion(textOf(song)) == withoutAppVersion(before));
        song.origins = std::vector{origin(song.instruments[0], Place::none), origin(song.instruments[1], Place::unknown)};
        CHECK(withoutAppVersion(textOf(song)) == withoutAppVersion(before));
        song.origins = std::vector{origin(Instrument{}, Place::own, "Snare")}; // It has another sound by now.
        CHECK(withoutAppVersion(textOf(song)) == withoutAppVersion(before));
    }
}

TEST_CASE("which kept sound an instrument belongs to is no difference between two songs")
{
    const Song song = opened(test::sampleSong()).song;
    Song other = song;
    other.origins = std::vector{origin(song.instruments[0], Place::own, "Snare")};
    CHECK(other == song);
}

TEST_CASE("a wrong kept sound in a file is one that nobody knows, and the rest of the song stays")
{
    const std::string text = textOf(songWithAllPlaces());
    const Song song = opened(text).song;
    const std::string name = R"("name": "Zap")";
    const std::string place = R"("place": "song")";
    struct Wrong {
        std::string before;
        std::string after;
    };
    for (const auto& [before, after] : {Wrong{place, R"("place": "team")"}, Wrong{place, R"("place": 5)"},
             Wrong{place, R"("place": "")"}, Wrong{name, R"("name": "")"}, Wrong{name, R"("name": ["Zap"])"}}) {
        CAPTURE(after);
        const OpenedSong wrong = opened(with(text, before, after));
        CHECK(wrong.song == song);
        CHECK(originIn(wrong.song, 0) == "own Snare \"9\"");
        CHECK(originIn(wrong.song, 1) == "unknown");
        CHECK(originIn(wrong.song, 2) == "none");
        REQUIRE_FALSE(wrong.report.repairs.empty());
        CHECK(has(wrong.report.repairs.kept().front(), "Instrument 2, its kept sound: "));
    }
}

TEST_CASE("the name of a kept sound in a file is never longer than that of a sound, and always UTF-8")
{
    Song song = songWithAllPlaces();
    const std::string longest(longestInstrumentName, 'x');
    song.origins.value[0].name = longest + "y";
    song.origins.value[1].name = "Z\xff";
    const OpenedSong again = opened(textOf(song));
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(originIn(again.song, 0) == "own " + longest);
    CHECK_FALSE(has(originIn(again.song, 1), "\xff"));

    const OpenedSong cut = opened(with(textOf(songWithAllPlaces()), R"("name": "Zap")", "\"name\": \"" + longest + "y\""));
    CHECK(originIn(cut.song, 1) == "song " + longest);
    CHECK_FALSE(cut.report.repairs.empty());
}

TEST_CASE("the file says which state a kept sound had, and only such a song has the newer number")
{
    const std::string before = textOf(songWithAllPlaces());
    Song song = songWithAllPlaces();
    song.origins.value[0].state = "51-00ff";
    const std::string text = textOf(song);
    CHECK(has(text, numbered(soundStateVersion)));
    CHECK(soundStateVersion == 24);
    CHECK(has(text, "\"oldestReader\": 2,"));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song.originOf(again.song.instruments[0]).state == "51-00ff");
    CHECK(again.song.originOf(again.song.instruments[1]).state.empty());
    CHECK(originIn(again.song, 0) == "own Snare \"9\"");
    CHECK(withoutAppVersion(textOf(again.song)) == withoutAppVersion(text));

    song.origins.value[0].state.clear();
    song.origins.value[2].state = "51-00ff"; // It belongs to no kept sound.
    CHECK(withoutAppVersion(textOf(song)) == withoutAppVersion(before));
}

TEST_CASE("a song keeps the number of the other things in it as long as it notes no state")
{
    Song song = songWithAllPlaces();
    song.trackGroups[0].mute = true;
    CHECK(has(textOf(song), numbered(trackGroupsVersion)));
    song.origins.value[0].state = "51-00ff";
    CHECK(has(textOf(song), numbered(soundStateVersion)));
}

TEST_CASE("a version that does not know the states says that a song with one comes from a newer version")
{
    // It reads up to the number of the volumes of four tracks, which came out before.
    REQUIRE(soundStateVersion > trackGroupsVersion);
    Song song = songWithAllPlaces();
    song.origins.value[0].state = "51-00ff";
    const std::string text = textOf(song);
    CHECK_FALSE(opened(text).report.newer);
    const OpenedSong later = opened(with(text, numbered(soundStateVersion), numbered(songFile.version + 1)));
    CHECK(later.report.newer);
    CHECK(later.report.keepOriginal());
}

TEST_CASE("a wrong state in a file is none, one that is too long is cut, and the kept sound is still known")
{
    Song song = songWithAllPlaces();
    song.origins.value[0].state = "51-00ff";
    const std::string text = textOf(song);
    const std::string longest(longestSoundState, 'x');
    struct Wrong {
        std::string after;
        std::string state;
    };
    for (const auto& [after, state] :
         {Wrong{"5", ""}, Wrong{"[\"51-00ff\"]", ""}, Wrong{'"' + longest + "y\"", longest}}) {
        CAPTURE(after);
        const OpenedSong wrong = opened(with(text, R"("state": "51-00ff")", "\"state\": " + after));
        CHECK(originIn(wrong.song, 0) == "own Snare \"9\"");
        CHECK(wrong.song.originOf(wrong.song.instruments[0]).state == state);
        CHECK_FALSE(wrong.report.repairs.empty());
    }
    song.origins.value[0].state = longest + "y";
    const OpenedSong again = opened(textOf(song));
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song.originOf(again.song.instruments[0]).state == longest);
}
