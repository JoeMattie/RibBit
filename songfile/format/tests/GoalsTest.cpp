// How the effects of FX 1 to 8 stand there and where they go, in the song file.

#include "songfile/format/FileKind.h"
#include "songfile/format/GoalNames.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::with;

namespace {

const SoundRules& rules = test::synthRules();
using Lines = std::vector<std::string>;

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

std::string numbered(int version)
{
    return "\"formatVersion\": " + std::to_string(version) + ",";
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

/// A reverb in FX 1, delays in FX 2 and 8, and a compressor in FX 3. FX 1 goes into FX 8, and FX 8 into FX 2.
Song songWithGoals()
{
    Song song = opened(test::sampleSong()).song;
    song.effects = {Reverb{}, Delay{}, Compressor{}};
    song.effects[7] = Delay{.isOn = false};
    song.effectGoals[0] = ToEffect{7};
    song.effectGoals[7] = ToEffect{1};
    return song;
}

} // namespace

TEST_CASE("where the effects go comes back from the file as it was")
{
    const Song song = songWithGoals();
    const std::string text = textOfSong(song);
    CHECK(has(text, "\"goes_to\": \"effect.8\""));
    CHECK(has(text, "\"goes_to\": \"effect.2\""));
    CHECK(has(text, numbered(effectGoalsVersion)));
    CHECK(effectGoalsVersion <= songFile.version);
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
}

TEST_CASE("an effect that goes to four tracks comes back, and only then the file has the number of a later version")
{
    Song song = songWithGoals();
    song.effectGoals[1] = ToGroup{3};
    const std::string text = textOfSong(song);
    CHECK(has(text, "\"goes_to\": \"group.4\""));
    CHECK(has(text, numbered(effectWaysVersion)));
    CHECK(effectWaysVersion > effectGoalsVersion);
    CHECK(effectWaysVersion <= songFile.version);
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
}

TEST_CASE("a compressor on Send comes back, and only then the file has the number of a later version")
{
    Song song = songWithGoals();
    song.effectsTurnedAround[2] = true;
    SUBCASE("to Master") {}
    SUBCASE("to four tracks") { song.effectGoals[2] = ToGroup{0}; }
    SUBCASE("into a delay, and a reverb into it")
    {
        song.effectGoals[2] = ToEffect{1};
        song.effectGoals[0] = ToEffect{2};
    }
    const std::string text = textOfSong(song);
    CHECK(has(text, "\"goes_to\": " + ("\"" + nameOf(song.effectGoals[2]) + "\"")));
    CHECK(has(text, numbered(effectWaysVersion)));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
}

TEST_CASE("a delay and a reverb on Insert come back, and only then the file has the number of a later version")
{
    Song song = songWithGoals();
    song.effectGoals = {};
    song.effectsTurnedAround[0] = song.effectsTurnedAround[7] = true;
    const std::string text = textOfSong(song);
    CHECK(has(text, "\"goes_to\": \"insert\""));
    CHECK(has(text, numbered(effectWaysVersion)));
    const OpenedSong again = opened(text);
    CHECK_FALSE(again.report.keepOriginal());
    CHECK(again.song == song);
    CHECK(goalOf(again.song, 0) == std::nullopt);
    CHECK(goalOf(again.song, 1) == EffectGoal{ToMaster{}});
}

TEST_CASE("the delay of a new song keeps where it goes, also before any track sends to it")
{
    Song song = makeNewSong();
    song.effectGoals[0] = ToGroup{1};
    CHECK(opened(textOfSong(song)).song.effectGoals == song.effectGoals);
}

TEST_CASE("a song whose effects all go to Master is written as before")
{
    Song song = songWithGoals();
    song.effectGoals = {};
    const std::string text = textOfSong(song);
    CHECK_FALSE(has(text, "goes_to"));
    CHECK(has(text, numbered(compressorVersion)));
    CHECK(opened(text).song.effectGoals == EffectGoals{});
}

TEST_CASE("a goal that only a later version can play becomes Master, and the file stays as it is")
{
    const std::string text = with(textOfSong(songWithGoals()), numbered(effectGoalsVersion), numbered(99));
    for (const std::string later :
        {"\"group.5\"", "\"effect.3\"", "\"effect.4\"", "\"effect.9\"", "5"}) {
        CAPTURE(later);
        const OpenedSong song = opened(with(text, "\"effect.8\"", later));
        CHECK(song.song.effectGoals[0] == EffectGoal{ToMaster{}});
        CHECK(song.song.effectGoals[7] == EffectGoal{ToEffect{1}});
        CHECK(song.song.effects == songWithGoals().effects);
        CHECK(song.report.losesParts);
        CHECK(song.report.keepOriginal());
        CHECK(song.report.repairs.empty());
        CHECK(song.report.newerParts.kept() == Lines{"FX 1: goes_to"});
    }
    CHECK_FALSE(opened(with(text, "\"effect.8\"", "\"master\"")).report.losesParts);

    Song onSend = songWithGoals();
    onSend.effectsTurnedAround[2] = true;
    onSend.effectGoals[2] = ToGroup{3};
    const OpenedSong song = opened(
        with(with(textOfSong(onSend), numbered(effectWaysVersion), numbered(99)), "\"group.4\"", "\"group.5\""));
    CHECK(goalOf(song.song, 2) == EffectGoal{ToMaster{}}); // It stays on Send.
    CHECK(song.report.losesParts);
}

TEST_CASE("a circle that another program has written is opened up")
{
    const OpenedSong song = opened(with(textOfSong(songWithGoals()), "\"effect.2\"", "\"effect.1\""));
    CHECK(song.song.effectGoals[0] == EffectGoal{ToEffect{7}});
    CHECK(song.song.effectGoals[7] == EffectGoal{ToMaster{}});
    CHECK(song.report.repairs.kept() == Lines{"FX 8: goes_to not known, and left out"});
}

TEST_CASE("only FX 1 to 8 have goals")
{
    Song before = opened(test::sampleSong()).song;
    before.masterEffects[1] = Reverb{};
    const std::string kind = "\"kind\": \"reverb\"";
    const OpenedSong song = opened(with(textOfSong(before), kind, kind + ", \"goes_to\": \"effect.1\""));
    CHECK(song.song == before);
    CHECK(song.report.repairs.kept() == Lines{"Master FX 2: goes_to not known, and left out"});
}
