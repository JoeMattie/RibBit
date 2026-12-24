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

TEST_CASE("the page and the marks stay on the position that plays when a drag moves it")
{
    struct Drag {
        std::vector<int> order;
        int playing, from, to;
        int after; // Where the position that plays stands then
    };
    const std::vector<Drag> drags{
        {.order = {0, 1, 2}, .playing = 0, .from = 0, .to = 2, .after = 2},
        {.order = {0, 1, 2}, .playing = 2, .from = 2, .to = 0, .after = 0},
        {.order = {0, 1, 2}, .playing = 0, .from = 2, .to = 0, .after = 1}, // Another one is dragged past it.
        {.order = {0, 0, 1}, .playing = 0, .from = 0, .to = 2, .after = 2}, // The same pattern plays elsewhere too.
        {.order = {0, 0, 1}, .playing = 0, .from = 0, .to = 1, .after = 1},
    };
    for (const auto& drag : drags) {
        for (const int stepsBefore : {1, 8, patternSteps - 2}) {
            INFO("order ", drag.order[0], drag.order[1], drag.order[2], ", ", drag.from, " to ", drag.to, " after ",
                 stepsBefore, " steps");
            PlayingRig rig(drag.order);
            const auto& workspace = rig.app.workspace;
            rig.tap(drag.playing);
            while (rig.heard().orderIndex != drag.playing || rig.heard().step != 0)
                rig.runSteps(1);
            rig.runSteps(stepsBefore);
            const PatternId pattern = workspace.shownPatternId();

            rig.drag(drag.from, drag.to);
            CHECK(rig.shown() == drag.after);
            rig.run(1); // A screen refresh in the same step
            CHECK(rig.shown() == drag.after);
            while (rig.heard().step < patternSteps - 1) {
                rig.runSteps(1);
                CHECK(rig.shown() == drag.after);
                CHECK(workspace.shownPatternId() == pattern);
                CHECK(workspace.isPlayheadShown());
                CHECK(rig.playingBoxes() == std::vector{drag.after});
            }
            rig.runSteps(1);
            CHECK(rig.shown() == (drag.after + 1) % 3);
            CHECK(workspace.isPlayheadShown());
        }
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

TEST_CASE("a copy that takes the number of the pattern that still plays is not heard before its turn")
{
    constexpr int noteStep = 8;
    auto song = songPlaying({0, 1});
    song.findPattern(numbered(0))->at({0, 0}) = Slot{};
    song.findPattern(numbered(1))->at({0, 0}) = Slot{};
    song.findPattern(numbered(1))->at({0, noteStep}) = Note{};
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

    SUBCASE("CLONE")
    {
        rig.press("Clone pattern");
    }
    SUBCASE("Paste (clone)")
    {
        rig.press("Paste group as clones");
    }
    CHECK(rig.order() == "01 00");
    CHECK(rig.run((patternSteps - 1) * rig.framesPerStep) == 0.0f); // The deleted one is empty, and plays to its end.
    CHECK(rig.run((noteStep + 1) * rig.framesPerStep) > 0.0f);
    CHECK(rig.heard().pattern == numbered(1));
}

TEST_CASE("NEW can use the last free number while the deleted pattern that had it plays on")
{
    std::vector<int> numbers(100);
    std::iota(numbers.begin(), numbers.end(), 0);
    auto song = songPlaying(numbers);
    song.findPattern(numbered(0))->at({0, 0}) = Slot{};
    PlayingRig rig({1});
    rig.app.workspace.togglePlay();
    rig.open(song);
    CHECK(rig.isGreyedOut("New pattern"));
    rig.start();
    rig.press("Delete");
    CHECK_FALSE(rig.isGreyedOut("New pattern"));
}

TEST_CASE("after the position that played was deleted, the one that took its place plays")
{
    PlayingRig rig({0, 1, 2});
    rig.press("Delete");
    rig.runSteps(patternSteps);
    CHECK(rig.heard() == PlayPosition{numbered(1), 0, 0});
}

TEST_CASE("after the position that plays was deleted, the next one stays on screen")
{
    PlayingRig rig({0, 1, 2});
    rig.press("Delete");
    rig.runSteps(2);
    CHECK(rig.app.workspace.shownPatternId() == numbered(1));
}

TEST_CASE("a new pattern stays on screen when a drag shifts the position that plays")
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

namespace {
// What the app says to the person.
struct Messages final : Workspace::Listener {
    explicit Messages(Workspace& workspaceToHear) : workspace(workspaceToHear) { workspace.addListener(this); }
    ~Messages() override { workspace.removeListener(this); }
    void messageToShow(const juce::String& text) override { all.add(text); }

    Workspace& workspace;
    juce::StringArray all;
};

// The places that are heard one after another, from now on.
std::vector<int> placesHeard(PlayingRig& rig, int patterns)
{
    std::vector<int> places;
    for (int pattern = 0; pattern < patterns; ++pattern) {
        places.push_back(rig.heard().orderIndex.value_or(-1));
        rig.runSteps(patternSteps);
    }
    return places;
}
} // namespace

TEST_CASE("Loop repeats the selected group, and the strip marks all of it")
{
    PlayingRig rig({0, 1, 2, 3});
    rig.tap(1);
    rig.runSteps(1);
    rig.selectGroup(1, 2);
    rig.app.workspace.setLooping(true);
    rig.deliverChanges();
    for (int place = 0; place < 4; ++place) {
        CAPTURE(place);
        const bool isLooped = rig.boxInView(place)->face().span == songs::BoxFace::Span::loop;
        CHECK(isLooped == (place == 1 || place == 2));
    }
    CHECK(placesHeard(rig, 5) == std::vector{1, 2, 1, 2, 1});
}

TEST_CASE("Loop repeats the position on screen when no group is selected")
{
    PlayingRig rig({0, 1, 2});
    rig.app.workspace.setLooping(true);
    CHECK(placesHeard(rig, 3) == std::vector{0, 0, 0});
    rig.tap(2);
    rig.runSteps(1);
    CHECK(placesHeard(rig, 3) == std::vector{2, 2, 2});
}

TEST_CASE("Loop goes on with a pattern that was added while another one looped")
{
    PlayingRig rig({0, 1});
    rig.app.workspace.setLooping(true);
    rig.press("New pattern");
    REQUIRE(rig.order() == "00 02 01");
    CHECK(placesHeard(rig, 3) == std::vector{0, 1, 1});
}

TEST_CASE("Loop skips a pattern in the group that has a break on step 1")
{
    PlayingRig rig({9});
    rig.app.workspace.togglePlay();
    rig.open(withBreak(songPlaying({0, 1, 2, 3}), 2, 0));
    rig.selectGroup(1, 3);
    rig.tap(1);
    rig.app.workspace.setLooping(true);
    rig.start();
    CHECK(placesHeard(rig, 4) == std::vector{1, 3, 1, 3});
}

TEST_CASE("Loop goes on with what is left of a group")
{
    PlayingRig rig({0, 1, 2, 3});
    rig.selectGroup(0, 2);
    rig.app.workspace.setLooping(true);
    REQUIRE(rig.app.workspace.change(removeFromOrder(0)));
    rig.deliverChanges();
    rig.runSteps(patternSteps);
    CHECK(placesHeard(rig, 3) == std::vector{0, 1, 0}); // Patterns 01 and 02, which moved up.
}

TEST_CASE("Loop stops and says why when nothing in it can play")
{
    PlayingRig rig({9});
    rig.app.workspace.togglePlay();
    Messages said(rig.app.workspace);

    SUBCASE("a tapped pattern that begins with a break, while another one loops")
    {
        rig.open(withBreak(songPlaying({0, 1, 2}), 1, 0));
        rig.app.workspace.setLooping(true);
        rig.start();
        rig.tap(1);
    }
    SUBCASE("a group of such patterns")
    {
        rig.open(withBreak(withBreak(songPlaying({0, 1, 2}), 1, 0), 2, 0));
        rig.start();
        rig.selectGroup(1, 2);
        rig.app.workspace.setLooping(true);
    }
    rig.runSteps(patternSteps);
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK(said.all.joinIntoString(" ").contains("pattern break"));
}

TEST_CASE("a tap on a position that is deleted before the step ends says that playback went on")
{
    PlayingRig rig({0, 1, 2});
    Messages said(rig.app.workspace);
    rig.tap(2);
    rig.press("Delete");
    REQUIRE(rig.order() == "00 01");
    rig.runSteps(1);
    CHECK(rig.heard() == PlayPosition{numbered(0), 0, 1});
    CHECK(said.all.size() == 1);
}

TEST_CASE("a tapped position is followed when an edit moves it before the step ends")
{
    PlayingRig rig({0, 0, 0, 1, 2});
    rig.tap(3);
    REQUIRE(rig.app.workspace.change(removeFromOrder(1)));
    rig.deliverChanges();
    rig.runSteps(1);
    CHECK(rig.heard() == PlayPosition{numbered(1), 2, 1});
}
