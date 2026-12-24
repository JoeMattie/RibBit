#include "core/model/Song.h"

#include <doctest/doctest.h>

#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

TEST_CASE("a new song is sound and has something to play")
{
    const Song song = makeNewSong();
    CHECK(findProblem(song) == std::nullopt);
    CHECK(song.order.size() == 1);
    CHECK(song.findPattern(song.order[0]) != nullptr);
}

TEST_CASE("a song that plays a missing pattern is not sound")
{
    Song song = makeNewSong();
    song.order.push_back(PatternId{7});
    CHECK(findProblem(song) != std::nullopt);
}

TEST_CASE("the earliest pattern break decides how many steps play")
{
    Pattern pattern;
    CHECK(playedStepCount(pattern) == 32);
    pattern.at({.track = 2, .step = 20}) = PatternBreak{};
    pattern.at({.track = 6, .step = 11}) = PatternBreak{};
    CHECK(playedStepCount(pattern) == 11);
    pattern.at({.track = 0, .step = 0}) = PatternBreak{};
    CHECK(playedStepCount(pattern) == 0);
}

TEST_CASE("the first pattern is shown as 0")
{
    CHECK(shownNumber(makeNewSong().order[0]) == 0);
    CHECK(shownNumber(PatternId{100}) == 99);
    CHECK(patternWithNumber(shownNumber(PatternId{42})) == PatternId{42});
}

TEST_CASE("a song keeps settings from a newer app, but no number that is not finite")
{
    Song song = makeNewSong();
    auto& controls = song.instruments[0].controls;
    controls = {{"waveform", "from_the_future"}, {"steps", UnknownValue{"[1, 2.50, null]"}}, {"cutoff", 440.0}};
    CHECK(findProblem(song) == std::nullopt);
    controls["cutoff"] = std::numeric_limits<double>::infinity();
    CHECK(findProblem(song) != std::nullopt);
}

TEST_CASE("a song holds up to 100 patterns and 500 positions")
{
    Song song = makeNewSong();
    for (int number = 1; number < 100; ++number)
        song.patterns.push_back({.id = patternWithNumber(number)});
    while (song.order.size() < 500)
        song.order.push_back(PatternId{1});
    CHECK(findProblem(song) == std::nullopt);

    Song longer = song;
    longer.order.push_back(PatternId{1});
    CHECK(findProblem(longer) == "A song can have 500 positions at most.");
    song.patterns.push_back({.id = patternWithNumber(100)});
    CHECK(findProblem(song) == "A song can have 100 patterns at most.");
}

TEST_CASE("patterns have numbers from 0 to 99, in any order and with gaps")
{
    Song song = makeNewSong();
    song.patterns.push_back({.id = patternWithNumber(99)});
    song.patterns.push_back({.id = patternWithNumber(40)});
    CHECK(findProblem(song) == std::nullopt);
    song.patterns.back().id = patternWithNumber(100);
    CHECK(findProblem(song) == "A pattern must have a number from 0 to 99.");
    song.patterns.back().id = PatternId{}; // Below 0.
    CHECK(findProblem(song) == "A pattern must have a number from 0 to 99.");
}

TEST_CASE("texts have a longest length, counted in characters")
{
    const auto isAllowed = [](auto change) {
        Song song = makeNewSong();
        change(song);
        return findProblem(song) == std::nullopt;
    };
    const auto accents = [](int count) {
        std::string text;
        for (int number = 0; number < count; ++number)
            text += "\xc3\xa9";
        return text;
    };
    CHECK(isAllowed([&](Song& song) { song.name = song.author = accents(100); }));
    CHECK(isAllowed([&](Song& song) { song.comment = accents(1000); }));
    CHECK(isAllowed([&](Song& song) { song.instruments[0].name = accents(40); }));
    CHECK_FALSE(isAllowed([&](Song& song) { song.name = accents(101); }));
    CHECK_FALSE(isAllowed([&](Song& song) { song.author = accents(101); }));
    CHECK_FALSE(isAllowed([&](Song& song) { song.comment = accents(1001); }));
    CHECK_FALSE(isAllowed([&](Song& song) { song.instruments[0].name = accents(41); }));
}

TEST_CASE("every new sound has its own identity, which a copy keeps and a comparison ignores")
{
    const Instrument one{.name = "Bass"};
    const Instrument other{.name = "Bass"};
    CHECK(one.sound != other.sound);
    CHECK(one == other);
    CHECK_FALSE(one == Instrument{.name = "Lead"});
    CHECK_FALSE(one == Instrument{.name = "Bass", .isDrum = true});
    CHECK_FALSE(one == Instrument{.name = "Bass", .synthVersion = SynthVersion{2}});
    CHECK_FALSE(one == Instrument{.name = "Bass", .controls = {{"volume", 1.0}}});

    Instrument copy = one;
    copy.controls["volume"] = 1.0;
    CHECK(copy.sound == one.sound);
}

TEST_CASE("every new pattern and place has its own identity, and a copy keeps it")
{
    const Song song = makeNewSong();
    const Song copy = song;
    CHECK(copy.order[0].identity == song.order[0].identity);
    CHECK(copy.patterns[0].identity == song.patterns[0].identity);

    const Song other = makeNewSong();
    CHECK(other.order[0].identity != song.order[0].identity);
    CHECK(other.patterns[0].identity != song.patterns[0].identity);
    CHECK(other == song); // Only what is saved counts.
}

TEST_CASE("a song keeps up to 200 saved sounds, each under a name of its own")
{
    Song song = makeNewSong();
    CHECK(song.savedSounds.empty());
    for (int count = 0; count < mostSavedSounds; ++count)
        song.savedSounds.push_back({.name = "Sound " + std::to_string(count), .controls = {}});
    CHECK(findProblem(song) == std::nullopt);
    CHECK(Song(song) == song);
    CHECK(makeNewSong() != song);

    Song tooMany = song;
    tooMany.savedSounds.push_back({.name = "One more", .controls = {}});
    CHECK(findProblem(tooMany) == "A song can have 200 saved sounds at most.");
    Song sameName = song;
    sameName.savedSounds[1].name = "Sound 0";
    CHECK(findProblem(sameName) == "Two saved sounds of a song have the same name.");
    Song longName = song;
    longName.savedSounds[1].name = std::string(longestInstrumentName + 1, 'a');
    CHECK(findProblem(longName).has_value());
}

TEST_CASE("a saved sound may be a copy of an instrument, because it never plays from the list")
{
    Song song = makeNewSong();
    song.savedSounds = {song.instruments[0]};
    CHECK(findProblem(song) == std::nullopt);
}

TEST_CASE("the playing order can be read as pattern ids")
{
    Song song = makeNewSong();
    song.order = {PatternId{3}, PatternId{1}, PatternId{3}};
    CHECK(patternsInOrder(song) == std::vector{PatternId{3}, PatternId{1}, PatternId{3}});
}

TEST_CASE("equal patterns, places or sounds that change places are equal, but not the same")
{
    Song song = makeNewSong();
    song.order = {PatternId{1}, PatternId{1}};
    Song swapped = song;
    CHECK(haveSameIdentities(song, swapped));
    std::swap(swapped.order[0], swapped.order[1]);
    CHECK(swapped == song);
    CHECK_FALSE(haveSameIdentities(song, swapped));

    Song renewed = song;
    renewed.patterns[0].identity = Identity();
    CHECK(renewed == song);
    CHECK_FALSE(haveSameIdentities(song, renewed));

    Song reloaded = song;
    reloaded.instruments[0].sound = Identity();
    CHECK(reloaded == song);
    CHECK_FALSE(haveSameIdentities(song, reloaded));
}

TEST_CASE("a copy that did not get its own identity is a problem")
{
    Song song = makeNewSong();
    song.order.push_back(PatternId{1});
    CHECK(findProblem(song) == std::nullopt);
    song.order.push_back(song.order[0]);
    CHECK(findProblem(song) != std::nullopt);
    song.order.back().identity = Identity();
    CHECK(findProblem(song) == std::nullopt);

    Pattern clone = song.patterns[0];
    clone.id = PatternId{2};
    song.patterns.push_back(clone);
    CHECK(findProblem(song) != std::nullopt);
    song.patterns.back().identity = Identity();
    CHECK(findProblem(song) == std::nullopt);

    song.instruments.push_back(song.instruments[0]);
    CHECK(findProblem(song) != std::nullopt);
    song.instruments.back().sound = Identity();
    CHECK(findProblem(song) == std::nullopt);
}
