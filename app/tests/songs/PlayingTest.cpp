#include "SongRig.h"

#include "core/edit/SongCommands.h"

#include <numeric>

using namespace iconsequence;
using test::numbered;
using test::songPlaying;
using test::SongRig;

namespace {
constexpr int patternSteps = stepCount;

// A song that is being played, and stands in the middle of a step.
struct PlayingRig : SongRig {
    explicit PlayingRig(const std::vector<int>& numbers) : SongRig(numbers) { start(); }

    void start()
    {
        app.workspace.togglePlay();
        run(framesPerStep / 2);
    }

    const PlayPosition& heard() const { return app.heard.heard().position; }

    // The places of the boxes that are marked as playing.
    std::vector<int> playingBoxes()
    {
        std::vector<int> places;
        for (int place = 0; place < std::ssize(app.editor.song().order); ++place)
            if (const auto* box = boxInView(place); box && box->face().playedSoFar)
                places.push_back(place);
        return places;
    }
};

Song withBreak(Song song, int number, int step)
{
    song.findPattern(numbered(number))->at({7, step}) = PatternBreak{};
    return song;
}
} // namespace

TEST_CASE("the strip marks the position that is heard, and how far it is")
{
    PlayingRig rig({0, 1, 2});
    CHECK(rig.playingBoxes() == std::vector{0});
    rig.runSteps(15);
    CHECK(rig.boxInView(0)->face().playedSoFar == doctest::Approx(0.5f));
    rig.runSteps(patternSteps - 15);
    CHECK(rig.playingBoxes() == std::vector{1});
    CHECK(rig.shown() == 1);
    rig.app.workspace.togglePlay();
    CHECK(rig.playingBoxes().empty());
}

TEST_CASE("tapping a box while playing shows it, and goes on there from the next step")
{
    PlayingRig rig({0, 1, 2});
    rig.runSteps(8); // Now on step 9.
    rig.tap(2);
    CHECK(rig.shown() == 2);
    CHECK(rig.heard() == PlayPosition{numbered(0), 0, 8}); // This step plays to its end.
    CHECK(rig.playingBoxes() == std::vector{0});
    rig.runSteps(1);
    CHECK(rig.heard() == PlayPosition{numbered(2), 2, 9});
    CHECK(rig.playingBoxes() == std::vector{2});
}

TEST_CASE("the last of several taps counts")
{
    PlayingRig rig({0, 1, 2});
    rig.tap(2);
    rig.tap(1);
    rig.runSteps(1);
    CHECK(rig.heard() == PlayPosition{numbered(1), 1, 1});
}

TEST_CASE("a tapped pattern that has no such step starts at step 1 of the next one that can play")
{
    PlayingRig rig({0});
    rig.app.workspace.togglePlay();
    const auto song = test::songPlaying({0, 1, 2});

    SUBCASE("it is shorter, so it starts at its own step 1")
    {
        rig.open(withBreak(song, 1, 4));
        rig.start();
        rig.runSteps(8);
        rig.tap(1);
        rig.runSteps(1);
        CHECK(rig.heard() == PlayPosition{numbered(1), 1, 0});
    }
    SUBCASE("it is skipped, so the one after it starts")
    {
        rig.open(withBreak(song, 1, 0));
        rig.start();
        rig.runSteps(8);
        rig.tap(1);
        CHECK(rig.shown() == 1);
        rig.runSteps(1);
        CHECK(rig.heard() == PlayPosition{numbered(2), 2, 0});
    }
}

TEST_CASE("tapping a box while stopped shows it, and Play starts there")
{
    SongRig rig({0, 1, 2});
    rig.tap(1);
    CHECK_FALSE(rig.app.workspace.isPlaying());
    rig.app.workspace.togglePlay();
    rig.run(100);
    CHECK(rig.app.heard.heard().position == PlayPosition{numbered(1), 1, 0});
}

TEST_CASE("selecting a group while playing does not disturb the song")
{
    PlayingRig rig({0, 1, 2, 3});
    rig.selectGroup(2, 3);
    rig.runSteps(1);
    CHECK(rig.heard() == PlayPosition{numbered(0), 0, 1});
    CHECK(rig.shown() == 0);
}

TEST_CASE("changes to the order are seen at once and heard when the pattern ends")
{
    PlayingRig rig({0, 1, 2});
    rig.runSteps(8);

    SUBCASE("a new pattern after the one that plays")
    {
        rig.press("New pattern");
        CHECK(rig.boxesInView() == "00 03 01 02");
        CHECK(rig.shown() == 1);
        rig.runSteps(8);
        CHECK(rig.heard().pattern == numbered(0));
        CHECK(rig.shown() == 1); // Still the new one, so that notes can go in while the old one plays on.
        rig.runSteps(patternSteps - 16);
        CHECK(rig.heard() == PlayPosition{numbered(3), 1, 0});
    }
    SUBCASE("a dragged box")
    {
        rig.drag(2, 1);
        rig.runSteps(8);
        CHECK(rig.heard().pattern == numbered(0));
        rig.runSteps(patternSteps - 16);
        CHECK(rig.heard() == PlayPosition{numbered(2), 1, 0});
    }
    SUBCASE("undo")
    {
        rig.press("New pattern");
        rig.undo();
        CHECK(rig.boxesInView() == "00 01 02");
        rig.runSteps(patternSteps - 8);
        CHECK(rig.heard() == PlayPosition{numbered(1), 1, 0});
    }
    SUBCASE("another number at the position that plays")
    {
        rig.press("Higher pattern number");
        CHECK(rig.boxesInView() == "01 01 02");
        CHECK(rig.app.workspace.shownPatternId() == numbered(1));
        rig.runSteps(8);
        CHECK(rig.heard().pattern == numbered(0));
    }
}

TEST_CASE("deleting the position that plays shows the next one at once, and the old one plays on")
{
    PlayingRig rig({0, 1, 2});
    rig.runSteps(8);
    rig.press("Delete");
    CHECK(rig.boxesInView() == "01 02");
    CHECK(rig.app.workspace.shownPatternId() == numbered(1));
    CHECK(rig.playingBoxes().empty()); // What plays is no longer in the song.
    rig.runSteps(8);
    CHECK(rig.heard().pattern == numbered(0));
}

TEST_CASE("new notes never take the number of an empty pattern that still plays")
{
    auto song = songPlaying({0, 1});
    song.findPattern(numbered(0))->at({0, 0}) = Slot{};
    PlayingRig rig({1});
    rig.app.workspace.togglePlay();
    rig.open(song);
    rig.selectGroup(1, 1);
    rig.press("Copy group");
    rig.press("Group");
    rig.tap(0);
    rig.start();
    rig.press("Delete");
    REQUIRE(rig.order() == "01");
    REQUIRE(rig.heard().pattern == numbered(0));

    SUBCASE("NEW")
    {
        rig.press("New pattern");
    }
    SUBCASE("CLONE")
    {
        rig.press("Clone pattern");
    }
    SUBCASE("Paste (clone)")
    {
        rig.press("Paste group as clones");
    }
    CHECK(rig.order() == "01 02");

    rig.undo();
    rig.app.workspace.togglePlay();
    rig.press("Clone pattern");
    CHECK(rig.order() == "01 00"); // Nothing plays now, so the number is free.
}

TEST_CASE("NEW can be used again when the last free number stops playing")
{
    std::vector<int> numbers(100);
    std::iota(numbers.begin(), numbers.end(), 0);
    auto song = songPlaying(numbers);
    song.findPattern(numbered(0))->at({0, 0}) = Slot{};
    PlayingRig rig({1});
    rig.app.workspace.togglePlay();
    rig.open(song);
    rig.start();
    rig.press("Delete");
    CHECK(rig.isGreyedOut("New pattern"));
    rig.app.workspace.togglePlay();
    CHECK_FALSE(rig.isGreyedOut("New pattern"));
}

// The next three show faults outside this folder. They may fail until those are fixed.

// The engine repeats a pattern that has left the order. The independent tests call this T4.
TEST_CASE("after the position that played was deleted, the one that took its place plays" * doctest::may_fail())
{
    PlayingRig rig({0, 1, 2});
    rig.press("Delete");
    rig.runSteps(patternSteps);
    CHECK(rig.heard() == PlayPosition{numbered(1), 0, 0});
}

// Workspace takes a playing pattern whose place has changed for one that has just begun, and shows it.
TEST_CASE("after the position that plays was deleted, the next one stays on screen" * doctest::may_fail())
{
    PlayingRig rig({0, 1, 2});
    rig.press("Delete");
    rig.runSteps(2);
    CHECK(rig.app.workspace.shownPatternId() == numbered(1));
}

TEST_CASE("a new pattern stays on screen when a drag shifts the position that plays" * doctest::may_fail())
{
    PlayingRig rig({0, 1, 2});
    rig.press("New pattern");
    rig.drag(3, 0);
    CHECK(rig.boxesInView() == "02 00 03 01");
    CHECK(rig.app.workspace.shownPatternId() == numbered(3));
    rig.runSteps(2);
    CHECK(rig.app.workspace.shownPatternId() == numbered(3));
}

TEST_CASE("the strip keeps the playing position in view until the person scrolls away")
{
    std::vector<int> numbers;
    for (int number = 0; number < 40; ++number)
        numbers.push_back(number);
    SongRig rig(numbers);
    for (int number = 0; number < 40; ++number) // Two steps for each, so that the test is quick.
        REQUIRE(rig.app.editor.apply(setSlot(numbered(number), {0, 2}, PatternBreak{})).ok());
    rig.deliverChanges();
    rig.app.workspace.togglePlay();
    rig.run(SongRig::framesPerStep / 2);

    const auto playUntil = [&](int place) {
        while (rig.app.heard.heard().position.orderIndex != place)
            rig.runSteps(1);
    };
    for (int place = 1; place < 40; ++place) {
        playUntil(place);
        CHECK(rig.strip.isInView(place));
    }
    playUntil(0); // Round again.
    CHECK(rig.strip.isInView(0));

    rig.press("Scroll forward");
    playUntil(3);
    CHECK_FALSE(rig.strip.isInView(3));
    CHECK(rig.shown() == 3); // The grid still follows.

    rig.press("Scroll back"); // Back to where it plays, so it follows again.
    CHECK(rig.strip.isInView(3));
    playUntil(25);
    CHECK(rig.strip.isInView(25));
}
