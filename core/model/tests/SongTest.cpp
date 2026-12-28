#include "core/model/Song.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <limits>
#include <string>
#include <utility>

using namespace iconsequence;

namespace {

/// On Windows, this memory is real. Elsewhere it is counted all the same.
template <typename Value>
void checkThatMapsCount()
{
    const std::size_t atFirst = allocationsOnThisThread();
    Value made;
    const std::size_t afterMaking = allocationsOnThisThread();
    CHECK(afterMaking > atFirst);
    const Value moved = std::move(made);
    CHECK(allocationsOnThisThread() > afterMaking);
}

} // namespace

TEST_CASE("whatever holds a map asks for memory when it is made and when it is moved, and the slots of a column do not")
{
    checkThatMapsCount<Pattern>();
    checkThatMapsCount<AutomationNote>();
    checkThatMapsCount<Instrument>();

    const std::size_t before = allocationsOnThisThread();
    const SlotGrid slots;
    const SlotGrid copy = slots;
    CHECK(copy == slots);
    CHECK(allocationsOnThisThread() == before);
}

TEST_CASE("a new song has one empty pattern, number 00, in its first row")
{
    const Song song = makeNewSong();
    CHECK(findProblem(song) == std::nullopt);
    REQUIRE(song.order.size() == 1);
    CHECK(slotsOf(song, song.order[0]) == SlotGrid{});
    CHECK(song.order[0] == Column::with(patternWithNumber(0)));
    REQUIRE(song.patterns.size() == 1);
    CHECK(shownNumber(song.patterns[0].id) == 0);
}

TEST_CASE("the tracks of a new song leave room for twelve of them")
{
    for (const TrackSettings& track : makeNewSong().tracks)
        CHECK(track.volume == Volume{60});
}

TEST_CASE("a song that plays a missing pattern is not sound")
{
    Song song = songWithFourPatterns();
    song.order.push_back(Column::with(PatternId{7}));
    CHECK(findProblem(song) != std::nullopt);
    song.order.back() = Column::with(PatternId{1});
    CHECK(findProblem(song) == std::nullopt);
    song.order.back().at(3) = PatternId{7};
    CHECK(findProblem(song) != std::nullopt);
}

TEST_CASE("a place in the order may have empty slots, but not only those")
{
    Song song = songWithFourPatterns();
    song.order.push_back(Column::with(PatternId{2}, 3));
    CHECK(findProblem(song) == std::nullopt);
    song.order.back() = Column{};
    CHECK(findProblem(song) == "A place in the playing order has no pattern.");
}

TEST_CASE("with Track Lock on, the number in a note does not count, and off, it does")
{
    Song song = songWithFourPatterns();
    const Note note{.pitch = Pitch{50}, .instrument = InstrumentNumber{99}, .velocity = Velocity{9}, .glide = true};
    song.patterns.at(0).at({1, 5}) = note;
    song.order.at(0).at(2) = song.patterns.at(0).id;
    CHECK(instrumentOn(song, 9, note) == InstrumentNumber{99});
    CHECK(slotsOf(song, song.order[0]).at({9, 5}) == Slot{note});

    song.trackLock = true;
    CHECK(instrumentOn(song, 9, note) == InstrumentNumber{10});
    Note expected = note;
    for (const int track : {1, 9}) {
        expected.instrument = InstrumentNumber{track + 1};
        CHECK(slotsOf(song, song.order[0]).at({track, 5}) == Slot{expected});
    }
}

TEST_CASE("the patterns of a place lie below each other")
{
    Song song = songWithFourPatterns();
    song.order.push_back(Column{.patterns = {PatternId{2}, std::nullopt, PatternId{1}, PatternId{2}}});
    song.findPattern(PatternId{1})->at({0, 5}) = Stop{};
    song.findPattern(PatternId{2})->at({2, 7}) = Note{};

    SlotGrid expected;
    expected.at({2 * tracksInPattern, 5}) = Stop{};
    expected.at({2, 7}) = expected.at({3 * tracksInPattern + 2, 7}) = Note{};
    CHECK(slotsOf(song, song.order[1]) == expected);
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            CHECK(slotAt(song, song.order[1], {track, step}) == expected.at({track, step}));
}

TEST_CASE("the earliest pattern break decides how many steps play")
{
    Pattern pattern;
    CHECK(playedStepCount(pattern) == 32);
    pattern.at({.track = 2, .step = 20}) = PatternBreak{};
    pattern.at({.track = 1, .step = 11}) = PatternBreak{};
    CHECK(playedStepCount(pattern) == 11);
    pattern.at({.track = 0, .step = 0}) = PatternBreak{};
    CHECK(playedStepCount(pattern) == 0);
}

TEST_CASE("the earliest break in any row ends the whole place")
{
    Song song = songWithFourPatterns();
    const auto played = [&] { return playedStepCount(song, song.order[0]); };
    CHECK(played() == 32);
    slotIn(song, 0, {.track = 1, .step = 20}) = PatternBreak{};
    CHECK(played() == 20);
    slotIn(song, 0, {.track = trackCount - 1, .step = 9}) = PatternBreak{};
    CHECK(played() == 9);
    song.order[0].at(3).reset();
    CHECK(played() == 20);
}

TEST_CASE("the first pattern is shown as 0")
{
    CHECK(shownNumber(makeNewSong().order[0].at(0).value()) == 0);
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

TEST_CASE("a song holds up to 1,000 patterns and 500 positions")
{
    Song song = songWithFourPatterns();
    for (int number = rowCount; number < 1000; ++number)
        song.patterns.push_back({.id = patternWithNumber(number)});
    while (song.order.size() < 500)
        song.order.push_back(Column::with(PatternId{1}));
    CHECK(findProblem(song) == std::nullopt);

    Song longer = song;
    longer.order.push_back(Column::with(PatternId{1}));
    CHECK(findProblem(longer) == "A song can have 500 columns at most.");
    song.patterns.push_back({.id = patternWithNumber(1000)});
    CHECK(findProblem(song) == "A song can have 1000 patterns at most.");
}

TEST_CASE("patterns have numbers from 0 to 999, with gaps, and stand in their order")
{
    Song song = songWithFourPatterns();
    song.patterns.push_back({.id = patternWithNumber(40)});
    song.patterns.push_back({.id = patternWithNumber(999)});
    CHECK(findProblem(song) == std::nullopt);
    song.patterns.back().id = patternWithNumber(1000);
    CHECK(findProblem(song) == "A pattern must have a number from 0 to 999.");
    song.patterns.back().id = patternWithNumber(39);
    CHECK(findProblem(song) == "The patterns are not in the order of their numbers.");
    song.patterns.front().id = PatternId{}; // Below 0.
    CHECK(findProblem(song) == "A pattern must have a number from 0 to 999.");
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

TEST_CASE("equal patterns, places or sounds that change places are equal, but not the same")
{
    Song song = songWithFourPatterns();
    song.order = inFirstRow({PatternId{1}, PatternId{1}});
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

    Song belongsElsewhere = song;
    belongsElsewhere.instruments[0].origin = Identity();
    CHECK(belongsElsewhere == song);
    CHECK_FALSE(haveSameIdentities(song, belongsElsewhere));
}

TEST_CASE("a copy that did not get its own identity is a problem")
{
    Song song = songWithFourPatterns();
    song.order.push_back(Column::with(PatternId{1}));
    CHECK(findProblem(song) == std::nullopt);
    song.order.push_back(song.order[0]);
    CHECK(findProblem(song) != std::nullopt);
    song.order.back().identity = Identity();
    CHECK(findProblem(song) == std::nullopt);

    Pattern clone = song.patterns[0];
    clone.id = patternWithNumber(rowCount);
    song.patterns.push_back(clone);
    CHECK(findProblem(song) != std::nullopt);
    song.patterns.back().identity = Identity();
    CHECK(findProblem(song) == std::nullopt);

    song.instruments.push_back(song.instruments[0]);
    CHECK(findProblem(song) != std::nullopt);
    song.instruments.back().sound = Identity();
    CHECK(findProblem(song) == std::nullopt);
}
