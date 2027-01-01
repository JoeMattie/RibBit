#include "SongRig.h"

#include "core/edit/SongCommands.h"

using namespace iconsequence;
using test::numbered;
using test::songPlaying;
using test::SongRig;

namespace {
constexpr int patternSteps = stepCount;

// A song that is being played, and stands in the middle of a step.
struct PlayingRig : SongRig {
    explicit PlayingRig(const std::vector<int>& numbers) : SongRig(numbers) { start(); }
    explicit PlayingRig(std::initializer_list<std::initializer_list<int>> columns) : SongRig(columns) { start(); }

    void start()
    {
        app.workspace.togglePlay();
        run(framesPerStep / 2);
    }

    const PlayPosition& heard() const { return app.heard.heard().position; }

    // The places of the columns that are marked as playing.
    std::vector<int> playingBoxes()
    {
        std::vector<int> places;
        for (int place = 0; auto* box = columnInView(place); ++place)
            if (box->number.face().playedSoFar)
                places.push_back(place);
        return places;
    }

    // Lets the song go on until this column, and no other, is marked as playing.
    void playUntilBoxIsMarked(int place)
    {
        const int longest = (static_cast<int>(app.editor.song().order.size()) + 1) * patternSteps;
        for (int step = 0; step < longest && playingBoxes() != std::vector{place}; ++step)
            runSteps(1);
        REQUIRE_MESSAGE(playingBoxes() == std::vector{place}, "Never marked as playing: the box of column ", place + 1);
    }

    // What the first row of the column on screen plays.
    std::optional<PatternId> shownPattern() const { return app.workspace.shownColumn().at(0); }
};

Song withBreak(Song song, int number, int step)
{
    song.findPattern(numbered(number))->at({tracksInPattern - 1, step}) = PatternBreak{};
    return song;
}

std::vector<int> placesStartingFrom(SongRig& rig, int count)
{
    std::vector<int> places;
    for (int step = 0; step < (count + 2) * patternSteps && static_cast<int>(places.size()) < count; ++step) {
        rig.runSteps(1);
        const auto& position = rig.app.heard.heard().position;
        if (position.step == 0)
            places.push_back(position.place.value_or(-1));
    }
    return places;
}

/// Types a note and checks that it goes into this column, also when it makes a new pattern in an empty slot.
void checkNoteGoesInColumn(SongRig& rig, int place)
{
    const Identity expected = rig.app.editor.song().order.at(static_cast<std::size_t>(place)).identity;
    CHECK(rig.app.workspace.shownColumn().identity == expected);
    const Song before = rig.app.editor.song();
    rig.app.workspace.enterNote(Pitch{100});
    rig.deliverChanges();
    const Song& after = rig.app.editor.song();
    bool changed = false;
    for (int row = 0; row < rowCount; ++row) {
        const auto beforeId = before.order.at(static_cast<std::size_t>(place)).at(row);
        const auto afterId = after.order.at(static_cast<std::size_t>(place)).at(row);
        if (!beforeId && afterId)
            changed = true;
        if (beforeId && afterId) {
            const Pattern* oldPattern = before.findPattern(*beforeId);
            const Pattern* newPattern = after.findPattern(*afterId);
            if (oldPattern && newPattern && oldPattern->slots != newPattern->slots)
                changed = true;
        }
    }
    CHECK(changed);
}
} // namespace

TEST_CASE("the strip marks the column that is heard, and how far it is")
{
    PlayingRig rig({0, 1, 2});
    CHECK(rig.playingBoxes() == std::vector{0});
    rig.runSteps(15);
    CHECK(rig.numberInView(0).playedSoFar == doctest::Approx(0.5f));
    rig.runSteps(patternSteps - 15);
    CHECK(rig.playingBoxes() == std::vector{1});
    CHECK(rig.shown() == 1);
    rig.app.workspace.togglePlay();
    CHECK(rig.playingBoxes().empty());
}

TEST_CASE("a tap while playing shows a column, and goes on there from the next step")
{
    PlayingRig rig({0, 1, 2});
    rig.runSteps(8); // Now on step 9.
    SUBCASE("on its number")
    {
        rig.tap(2);
        CHECK(rig.selected() == "3");
    }
    SUBCASE("on its pattern")
    {
        rig.tap(OrderSlot{2, 0});
        CHECK(rig.selected() == "3:1");
    }
    CHECK(rig.heard() == PlayPosition{0, 8}); // This step plays to its end.
    CHECK(rig.playingBoxes() == std::vector{0});
    rig.runSteps(1);
    CHECK(rig.heard() == PlayPosition{2, 9});
    CHECK(rig.playingBoxes() == std::vector{2});
}

TEST_CASE("a tap on an empty slot while playing selects it and shows its column, and the music stays where it is")
{
    PlayingRig rig({{0, 1}, {2, 3}, {4}});
    rig.runSteps(8); // Now on step 9.
    rig.tap(OrderSlot{2, 1});
    CHECK(rig.selected() == "3:2");
    CHECK(rig.selectedInView() == "3:2");
    rig.runSteps(1);
    CHECK(rig.heard() == PlayPosition{0, 9});
    CHECK(rig.playingBoxes() == std::vector{0});
    CHECK(rig.shown() == 2);

    rig.press("New");
    CHECK(rig.order() == "00/01 02/03 04/05");
    CHECK(rig.selected() == "3:2");
    rig.runSteps(patternSteps - 9);
    CHECK(rig.heard() == PlayPosition{1, 0});
}

TEST_CASE("NEW goes into the empty slot that was tapped, also after the next column has begun")
{
    PlayingRig rig({{0, 1}, {2, 3}, {4, 5}, {6}});
    rig.tap(OrderSlot{3, 1});
    rig.runSteps(patternSteps + 1);
    REQUIRE(rig.playingBoxes() == std::vector{1});
    CHECK(rig.selected() == "4:2");
    CHECK(rig.selectedInView() == "4:2");
    rig.press("New");
    CHECK(rig.order() == "00/01 02/03 04/05 06/07");
    CHECK(rig.selected() == "4:2");

    rig.runSteps(patternSteps); // Now that something is in it, the screen follows the music again.
    REQUIRE(rig.playingBoxes() == std::vector{2});
    CHECK(rig.selected() == "3:2");
}

TEST_CASE("the screen follows the music again after another tap, To start or a new start")
{
    PlayingRig rig({{0, 1}, {2}, {3, 4}, {5}});
    rig.tap(OrderSlot{1, 1});
    rig.runSteps(patternSteps * 2 + 1);
    REQUIRE(rig.playingBoxes() == std::vector{2});
    REQUIRE(rig.selected() == "2:2");
    int next = 0;
    SUBCASE("a tap on a pattern")
    {
        rig.tap(OrderSlot{1, 0});
        next = 2;
    }
    SUBCASE("a tap on a number")
    {
        rig.tap(2);
        next = 3;
    }
    SUBCASE("To start")
    {
        rig.app.workspace.backToStart();
        next = 2;
    }
    SUBCASE("Stop and Play")
    {
        rig.app.workspace.togglePlay();
        rig.start();
        next = 2;
    }
    rig.runSteps(1);
    for (int waited = 0; waited < 4 * patternSteps && rig.playingBoxes() != std::vector{next}; ++waited)
        rig.runSteps(1);
    REQUIRE(rig.playingBoxes() == std::vector{next});
    CHECK(rig.shown() == next);
}

TEST_CASE("with Loop on, a pattern dropped in another column leaves the screen at the empty slot that was tapped")
{
    PlayingRig rig({{0, 1}, {2}, {3, 4}, {5}});
    rig.app.workspace.setLooping(true);
    rig.tap(OrderSlot{1, 1});
    REQUIRE(rig.app.workspace.staysAtSlot());
    rig.mouse.press(rig.middleOf(OrderSlot{2, 1}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 2}));
    rig.mouse.release();
    rig.deliverChanges();
    REQUIRE(rig.order() == "00/01 02 03 05/--/04");
    CHECK(rig.app.workspace.staysAtSlot());
    CHECK(rig.selected() == "2:2");
}

TEST_CASE("the empty slot that was tapped stays the one with the frame when Undo takes away a column before it")
{
    PlayingRig rig({{0, 1}, {2, 3}, {4}, {5, 6}});
    rig.press("Repeat"); // Of the whole first column.
    REQUIRE(rig.order() == "00/01 00/01 02/03 04 05/06");
    rig.tap(OrderSlot{3, 1});
    rig.undo();
    CHECK(rig.selected() == "3:2");
    CHECK(rig.selectedInView() == "3:2");
    rig.runSteps(patternSteps + 1);
    REQUIRE(rig.playingBoxes() == std::vector{1});
    CHECK(rig.selected() == "3:2");
    rig.press("New");
    CHECK(rig.order() == "00/01 02/03 04/07 05/06");
}

TEST_CASE("Undo, Redo and DELETE while an empty slot holds the screen")
{
    PlayingRig rig({{0, 1}, {2, 3}, {4}, {5, 6}});
    SUBCASE("when they empty and fill this slot, it holds the screen while it is empty")
    {
        rig.tap(OrderSlot{2, 1});
        rig.press("New");
        REQUIRE(rig.order() == "00/01 02/03 04/07 05/06");
        rig.undo();
        rig.runSteps(patternSteps + 1);
        REQUIRE(rig.playingBoxes() == std::vector{1});
        CHECK(rig.selected() == "3:2");
        rig.redo();
        CHECK(rig.order() == "00/01 02/03 04/07 05/06");
        CHECK(rig.selected() == "3:2");
        rig.runSteps(2 * patternSteps);
        REQUIRE(rig.playingBoxes() == std::vector{3});
        CHECK(rig.selected() == "4:2");
    }
    SUBCASE("DELETE empties it again, and it holds the screen again")
    {
        rig.tap(OrderSlot{2, 1});
        rig.press("New");
        rig.press("Delete");
        REQUIRE(rig.order() == "00/01 02/03 04 05/06");
        rig.runSteps(patternSteps + 1);
        REQUIRE(rig.playingBoxes() == std::vector{1});
        CHECK(rig.selected() == "3:2");
    }
    SUBCASE("a column that comes back elsewhere is shown, and then the screen follows the music again")
    {
        REQUIRE(rig.app.workspace.change(removeFromOrder(1)));
        rig.deliverChanges();
        rig.tap(OrderSlot{1, 1});
        rig.undo();
        REQUIRE(rig.order() == "00/01 02/03 04 05/06");
        CHECK(rig.selected() == "2:2");
        rig.runSteps(2 * patternSteps + 1);
        REQUIRE(rig.playingBoxes() == std::vector{2});
        CHECK(rig.selected() == "3:2"); // The slot that held the screen before.
        rig.runSteps(patternSteps);
        REQUIRE(rig.playingBoxes() == std::vector{3});
        CHECK(rig.selected() == "4:2");
    }
    SUBCASE("a column that goes away before it leaves the frame on the same slot")
    {
        REQUIRE(rig.app.workspace.change(removeFromOrder(1)));
        rig.deliverChanges();
        rig.undo();
        rig.tap(OrderSlot{2, 1});
        rig.redo();
        REQUIRE(rig.order() == "00/01 04 05/06");
        CHECK(rig.selected() == "2:2");
        rig.runSteps(2 * patternSteps + 1);
        REQUIRE(rig.playingBoxes() == std::vector{2});
        CHECK(rig.selected() == "2:2");
        rig.press("New");
        CHECK(rig.order() == "00/01 04/07 05/06");
    }
}

TEST_CASE("Undo and Redo keep the screen and the music in the column that plays when another one looks the same")
{
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        const auto play = [&](PlayingRig& rig) {
            rig.app.workspace.setLooping(isLooping);
            rig.tap(OrderSlot{0, 0});
            rig.runSteps(1);
        };
        const auto check = [&](PlayingRig& rig, const std::string& order) {
            CHECK(rig.order() == order);
            CHECK(rig.selected() == "1:1");
            rig.runSteps(1);
            CHECK(rig.playingBoxes() == std::vector{0});
            CHECK(rig.selected() == "1:1");
            rig.runSteps(patternSteps);
            CHECK(rig.playingBoxes() == std::vector{isLooping ? 0 : 1});
            CHECK(rig.shown() == (isLooping ? 0 : 1));
        };
        {
            INFO("Undo of another number");
            PlayingRig rig({0, 1});
            play(rig);
            rig.press("Higher pattern number");
            REQUIRE(rig.order() == "01 01");
            rig.undo();
            check(rig, "00 01");
        }
        {
            INFO("Undo of DELETE of a pattern");
            PlayingRig rig({{1, 0}, {-1, 0}});
            play(rig);
            rig.press("Delete");
            REQUIRE(rig.order() == "--/00 --/00");
            rig.undo();
            check(rig, "01/00 --/00");
        }
        {
            INFO("Redo of another number");
            PlayingRig rig({0, 0});
            play(rig);
            rig.press("Higher pattern number");
            rig.undo();
            REQUIRE(rig.order() == "00 00");
            rig.redo();
            check(rig, "01 00");
        }
    }
}

TEST_CASE("Undo keeps the empty slot that holds the screen when another column looks the same")
{
    for (const bool musicHasLeft : {false, true}) {
        CAPTURE(musicHasLeft);
        PlayingRig rig({0, 1, 2});
        rig.tap(OrderSlot{0, 0});
        rig.press("Higher pattern number");
        rig.tap(OrderSlot{0, 1});
        rig.runSteps(musicHasLeft ? patternSteps + 1 : 1);
        REQUIRE(rig.playingBoxes() == std::vector{musicHasLeft ? 1 : 0});
        REQUIRE(rig.order() == "01 01 02");
        rig.undo();
        CHECK(rig.order() == "00 01 02");
        CHECK(rig.selected() == "1:2");
        rig.runSteps(patternSteps);
        REQUIRE(rig.playingBoxes() == std::vector{musicHasLeft ? 2 : 1});
        CHECK(rig.selected() == "1:2");
    }
}

TEST_CASE("when Undo takes the column that plays out of the song, the screen goes to its patterns or to what came back")
{
    const auto placesAfterUndo = [](PlayingRig& rig, int count) {
        std::vector<int> places;
        for (int step = 0; step < (count + 2) * patternSteps && static_cast<int>(places.size()) < count; ++step) {
            rig.runSteps(1);
            if (rig.heard().step == 0)
                places.push_back(rig.heard().place.value_or(-1));
        }
        return places;
    };
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        {
            INFO("another column has the same patterns");
            PlayingRig rig({0, 1});
            rig.app.workspace.setLooping(isLooping);
            rig.press("Repeat");
            REQUIRE(rig.order() == "00 00 01");
            rig.tap(1);
            rig.runSteps(1);
            REQUIRE(rig.playingBoxes() == std::vector{1});
            rig.undo();
            CHECK(rig.order() == "00 01");
            CHECK(rig.shown() == 0);
            CHECK(placesAfterUndo(rig, 3) == (isLooping ? std::vector{0, 0, 0} : std::vector{1, 0, 1}));
        }
        {
            INFO("no other column has them, but one gets its pattern back");
            PlayingRig rig({{0, 1}, {2}});
            rig.app.workspace.setLooping(isLooping);
            rig.drag(OrderSlot{0, 1}, OrderSlot{2, 0});
            REQUIRE(rig.order() == "00 02 01");
            rig.tap(2);
            rig.runSteps(1);
            REQUIRE(rig.playingBoxes() == std::vector{2});
            rig.undo();
            CHECK(rig.order() == "00/01 02");
            CHECK(rig.shown() == 0);
            CHECK(placesAfterUndo(rig, 3) == (isLooping ? std::vector{0, 0, 0} : std::vector{0, 1, 0}));
        }
    }
}

TEST_CASE("Redo shows the column that plays again after Undo and Redo while the screen was following the music")
{
    const auto dragAndPlay = [](PlayingRig& rig) -> Identity {
        rig.drag(OrderSlot{0, 1}, OrderSlot{3, 0});
        REQUIRE(rig.order() == "00 02 03 01");
        const Identity played = rig.app.editor.song().order.at(3).identity;
        rig.tap(3); // With Loop, a drag leaves the music where it is.
        rig.playUntilBoxIsMarked(3);
        return played;
    };
    const auto placesFrom = [](PlayingRig& rig, int count) {
        std::vector<int> places;
        for (int step = 0; step < (count + 2) * patternSteps && static_cast<int>(places.size()) < count; ++step) {
            rig.runSteps(1);
            if (rig.heard().step == 0)
                places.push_back(rig.heard().place.value_or(-1));
        }
        return places;
    };
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        {
            INFO("the screen and a typed note");
            PlayingRig rig({{0, 1}, {2}, {3}});
            rig.app.workspace.setLooping(isLooping);
            const Identity played = dragAndPlay(rig);
            rig.undo();
            REQUIRE(rig.shown() == 0);
            rig.redo();
            CHECK(rig.shown() == 3);
            CHECK(rig.app.workspace.shownColumn().identity == played);
            rig.app.workspace.enterNote(Pitch{100});
            rig.deliverChanges();
            const auto* note = std::get_if<Note>(&rig.app.editor.song().findPattern(numbered(1))->at({0, 0}));
            REQUIRE(note != nullptr);
            CHECK(note->pitch == Pitch{100});
        }
        {
            INFO("the music after the pattern ends");
            PlayingRig rig({{0, 1}, {2}, {3}});
            rig.app.workspace.setLooping(isLooping);
            dragAndPlay(rig);
            rig.undo();
            REQUIRE(rig.shown() == 0);
            rig.redo();
            REQUIRE(rig.shown() == 3);
            CHECK(placesFrom(rig, 3) == (isLooping ? std::vector{3, 3, 3} : std::vector{0, 1, 2}));
        }
        {
            INFO("after a tap on another column before Undo");
            PlayingRig rig({{0, 1}, {2}, {3}});
            rig.app.workspace.setLooping(isLooping);
            dragAndPlay(rig);
            rig.tap(1);
            rig.undo();
            rig.redo();
            CHECK(rig.shown() == 0);
        }
    }
}

TEST_CASE("Undo of a new column shows the column that plays again")
{
    const auto placesFrom = [](PlayingRig& rig, int count) {
        std::vector<int> places;
        for (int step = 0; step < (count + 2) * patternSteps && static_cast<int>(places.size()) < count; ++step) {
            rig.runSteps(1);
            if (rig.heard().step == 0)
                places.push_back(rig.heard().place.value_or(-1));
        }
        return places;
    };
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        for (const auto* button : {"New", "Clone", "Repeat"}) {
            CAPTURE(button);
            PlayingRig rig({0, 1, 2});
            rig.app.workspace.setLooping(isLooping);
            const Identity playing = rig.app.editor.song().order.at(0).identity;
            const PatternId playingPattern = rig.app.editor.song().order.at(0).at(0).value();
            rig.press(button);
            REQUIRE(rig.shown() == 1);
            rig.undo();
            CHECK(rig.shown() == 0);
            CHECK(rig.app.workspace.shownColumn().identity == playing);
            rig.app.workspace.enterNote(Pitch{100});
            rig.deliverChanges();
            const auto* note = std::get_if<Note>(&rig.app.editor.song().findPattern(playingPattern)->at({0, 0}));
            REQUIRE(note != nullptr);
            CHECK(note->pitch == Pitch{100});
            CHECK(placesFrom(rig, 3) == (isLooping ? std::vector{0, 0, 0} : std::vector{1, 2, 0}));
        }
    }
}

TEST_CASE("a tap on another column or an empty slot holds the screen while Undo takes away a new column")
{
    {
        INFO("another column");
        PlayingRig rig({0, 1, 2});
        rig.press("New");
        rig.tap(2);
        const Identity clicked = rig.app.editor.song().order.at(2).identity;
        const PatternId clickedPattern = rig.app.editor.song().order.at(2).at(0).value();
        rig.undo();
        CHECK(rig.order() == "00 01 02");
        CHECK(rig.shown() == 1);
        CHECK(rig.app.workspace.shownColumn().identity == clicked);
        rig.app.workspace.enterNote(Pitch{100});
        rig.deliverChanges();
        const auto* note = std::get_if<Note>(&rig.app.editor.song().findPattern(clickedPattern)->at({0, 0}));
        REQUIRE(note != nullptr);
        CHECK(note->pitch == Pitch{100});
    }
    {
        INFO("an empty slot");
        PlayingRig rig({{0}, {1}});
        const Identity second = rig.app.editor.song().order.at(1).identity;
        rig.press("New");
        rig.tap(OrderSlot{2, 1});
        rig.undo();
        CHECK(rig.order() == "00 01");
        CHECK(rig.shown() == 1);
        CHECK(rig.app.workspace.shownColumn().identity == second);
        CHECK(rig.app.workspace.selectedSlot() == OrderSlot{1, 1});
        rig.app.workspace.tapSlot({tracksInPattern, 0});
        rig.app.workspace.enterNote(Pitch{100});
        rig.deliverChanges();
        CHECK(rig.app.workspace.shownColumn().identity == second);
        const auto added = rig.app.workspace.shownColumn().at(1);
        REQUIRE(added.has_value());
        const auto* note = std::get_if<Note>(&rig.app.editor.song().findPattern(*added)->at({0, 0}));
        REQUIRE(note != nullptr);
        CHECK(note->pitch == Pitch{100});
    }
}

TEST_CASE("Undo of a deleted group shows the playing column when it came back, and otherwise the first that came back")
{
    const auto placesFrom = [](PlayingRig& rig, int count) {
        std::vector<int> places;
        for (int step = 0; step < (count + 2) * patternSteps && static_cast<int>(places.size()) < count; ++step) {
            rig.runSteps(1);
            if (rig.heard().step == 0)
                places.push_back(rig.heard().place.value_or(-1));
        }
        return places;
    };
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        {
            INFO("the column that plays came back with the group");
            PlayingRig rig({0, 1, 2, 3});
            rig.playUntilBoxIsMarked(2);
            rig.app.workspace.setLooping(isLooping);
            const Identity playing = rig.app.editor.song().order.at(2).identity;
            const PatternId playedPattern = rig.app.editor.song().order.at(2).at(0).value();
            const Identity firstOfGroup = rig.app.editor.song().order.at(1).identity;
            rig.app.workspace.setGroup(PlaceRange{1, 2});
            rig.app.workspace.showPlace(0);
            rig.press("Delete");
            REQUIRE(rig.order() == "00 03");
            rig.undo();
            CHECK(rig.order() == "00 01 02 03");
            CHECK(rig.shown() == 2);
            CHECK(rig.app.workspace.shownColumn().identity == playing);
            CHECK(rig.app.workspace.shownColumn().identity != firstOfGroup);
            rig.app.workspace.enterNote(Pitch{100});
            rig.deliverChanges();
            const auto* note = std::get_if<Note>(&rig.app.editor.song().findPattern(playedPattern)->at({0, 0}));
            REQUIRE(note != nullptr);
            CHECK(note->pitch == Pitch{100});
            CHECK(placesFrom(rig, 3) == (isLooping ? std::vector{2, 2, 2} : std::vector{3, 0, 1}));
        }
        {
            INFO("the column that plays is outside the group");
            PlayingRig rig({0, 1, 2, 3, 4});
            rig.playUntilBoxIsMarked(3);
            rig.app.workspace.setLooping(isLooping);
            const Identity firstOfGroup = rig.app.editor.song().order.at(1).identity;
            const PatternId firstPattern = rig.app.editor.song().order.at(1).at(0).value();
            rig.app.workspace.setGroup(PlaceRange{1, 2});
            rig.app.workspace.showPlace(0);
            rig.press("Delete");
            REQUIRE(rig.order() == "00 03 04");
            rig.undo();
            CHECK(rig.order() == "00 01 02 03 04");
            CHECK(rig.shown() == 1);
            CHECK(rig.app.workspace.shownColumn().identity == firstOfGroup);
            rig.app.workspace.enterNote(Pitch{100});
            rig.deliverChanges();
            const auto* note = std::get_if<Note>(&rig.app.editor.song().findPattern(firstPattern)->at({0, 0}));
            REQUIRE(note != nullptr);
            CHECK(note->pitch == Pitch{100});
            CHECK(placesFrom(rig, 3) == (isLooping ? std::vector{1, 1, 1} : std::vector{4, 0, 1}));
        }
    }
}

TEST_CASE("Undo and Redo of notes in another column keep the changed column on screen")
{
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        SongRig rig({0, 1, 2});
        const Identity first = rig.app.editor.song().order.at(0).identity;
        rig.tap(0);
        for (const int pitch : {60, 61, 62}) {
            rig.app.workspace.enterNote(Pitch{pitch});
            rig.deliverChanges();
        }
        rig.tap(1);
        rig.app.workspace.togglePlay();
        rig.run(test::Rig::framesPerStep / 2);
        rig.app.workspace.setLooping(isLooping);
        rig.runSteps(1);
        const auto checkFirst = [&] {
            CHECK(rig.shown() == 0);
            CHECK(rig.app.workspace.shownColumn().identity == first);
            if (isLooping)
                CHECK(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
        };
        for (int count = 0; count < 3; ++count) {
            rig.undo();
            checkFirst();
        }
        for (int count = 0; count < 2; ++count) {
            rig.redo();
            checkFirst();
        }
        checkNoteGoesInColumn(rig, 0);
        CHECK(placesStartingFrom(rig, 3) == (isLooping ? std::vector{0, 0, 0} : std::vector{2, 0, 1}));
    }
}

TEST_CASE("Undo of a new note keeps the screen on the column typed after an earlier Undo")
{
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        SongRig rig({0, 1, 2});
        const Identity first = rig.app.editor.song().order.at(0).identity;
        rig.tap(0);
        rig.app.workspace.enterNote(Pitch{60});
        rig.app.workspace.enterNote(Pitch{61});
        rig.deliverChanges();
        rig.tap(1);
        rig.app.workspace.togglePlay();
        rig.run(test::Rig::framesPerStep / 2);
        rig.app.workspace.setLooping(isLooping);
        rig.runSteps(1);
        rig.undo();
        REQUIRE(rig.shown() == 0);
        rig.app.workspace.enterNote(Pitch{72});
        rig.deliverChanges();
        CHECK(rig.shown() == 0);
        rig.undo();
        CHECK(rig.shown() == 0);
        CHECK(rig.app.workspace.shownColumn().identity == first);
        if (isLooping)
            CHECK(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
        checkNoteGoesInColumn(rig, 0);
        CHECK(placesStartingFrom(rig, 3) == (isLooping ? std::vector{0, 0, 0} : std::vector{2, 0, 1}));
    }
}

TEST_CASE("Undo of an earlier change keeps the screen on the column where a note was undone")
{
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        SongRig rig({0, 1, 2});
        const Identity first = rig.app.editor.song().order.at(0).identity;
        REQUIRE(rig.app.workspace.change(setTempo(Tempo{130})));
        rig.deliverChanges();
        rig.tap(0);
        rig.app.workspace.enterNote(Pitch{60});
        rig.deliverChanges();
        rig.tap(1);
        rig.app.workspace.togglePlay();
        rig.run(test::Rig::framesPerStep / 2);
        rig.app.workspace.setLooping(isLooping);
        rig.runSteps(1);
        rig.undo();
        REQUIRE(rig.shown() == 0);
        rig.undo();
        CHECK(rig.shown() == 0);
        CHECK(rig.app.workspace.shownColumn().identity == first);
        if (isLooping)
            CHECK(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
        checkNoteGoesInColumn(rig, 0);
        CHECK(placesStartingFrom(rig, 3) == (isLooping ? std::vector{0, 0, 0} : std::vector{2, 0, 1}));
    }
}

TEST_CASE("Undo after tapping an empty slot keeps the screen on that slot")
{
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        SongRig rig({0, 1, 2});
        const Identity first = rig.app.editor.song().order.at(0).identity;
        rig.tap(0);
        rig.app.workspace.enterNote(Pitch{60});
        rig.app.workspace.enterNote(Pitch{61});
        rig.deliverChanges();
        rig.tap(1);
        rig.app.workspace.togglePlay();
        rig.run(test::Rig::framesPerStep / 2);
        rig.app.workspace.setLooping(isLooping);
        rig.runSteps(1);
        rig.undo();
        REQUIRE(rig.shown() == 0);
        rig.tap(OrderSlot{0, 1});
        REQUIRE(rig.app.workspace.selectedSlot() == OrderSlot{0, 1});
        rig.undo();
        CHECK(rig.shown() == 0);
        CHECK(rig.app.workspace.shownColumn().identity == first);
        CHECK(rig.app.workspace.selectedSlot() == OrderSlot{0, 1});
        if (isLooping)
            CHECK(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
        checkNoteGoesInColumn(rig, 0);
        CHECK(placesStartingFrom(rig, 3) == (isLooping ? std::vector{0, 0, 0} : std::vector{2, 0, 1}));
    }
}

TEST_CASE("Redo after tapping an empty slot keeps the screen on that slot")
{
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        SongRig rig({{0, 1}, {2}, {3}});
        rig.drag(OrderSlot{0, 1}, OrderSlot{3, 0});
        REQUIRE(rig.order() == "00 02 03 01");
        const Identity first = rig.app.editor.song().order.at(0).identity;
        rig.tap(3);
        rig.app.workspace.togglePlay();
        rig.run(test::Rig::framesPerStep / 2);
        rig.app.workspace.setLooping(isLooping);
        rig.runSteps(1);
        rig.undo();
        REQUIRE(rig.shown() == 0);
        rig.tap(OrderSlot{0, 2});
        REQUIRE(rig.app.workspace.selectedSlot() == OrderSlot{0, 2});
        rig.redo();
        CHECK(rig.shown() == 0);
        CHECK(rig.app.workspace.shownColumn().identity == first);
        CHECK(rig.app.workspace.selectedSlot() == OrderSlot{0, 2});
        if (isLooping)
            CHECK(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
        checkNoteGoesInColumn(rig, 0);
        CHECK(placesStartingFrom(rig, 3) == (isLooping ? std::vector{0, 0, 0} : std::vector{0, 1, 2}));
    }
}

TEST_CASE("an empty slot that was tapped before Play does not hold the screen")
{
    SongRig rig(std::vector<test::ColumnNumbers>{{0}, {1}, {2}});
    rig.tap(OrderSlot{0, 1});
    rig.app.workspace.togglePlay();
    rig.runSteps(patternSteps + 1);
    CHECK(rig.selected() == "2:2");
}

TEST_CASE("the last of several taps counts")
{
    PlayingRig rig({0, 1, 2});
    rig.tap(2);
    rig.tap(1);
    rig.runSteps(1);
    CHECK(rig.heard() == PlayPosition{1, 1});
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
        CHECK(rig.heard() == PlayPosition{1, 0});
    }
    SUBCASE("it is skipped, so the one after it starts")
    {
        rig.open(withBreak(song, 1, 0));
        rig.start();
        rig.runSteps(8);
        rig.tap(1);
        CHECK(rig.shown() == 1);
        rig.runSteps(1);
        CHECK(rig.heard() == PlayPosition{2, 0});
    }
}

TEST_CASE("a tap on a column while stopped shows it, and Play starts there")
{
    SongRig rig({0, 1, 2});
    rig.tap(1);
    CHECK_FALSE(rig.app.workspace.isPlaying());
    rig.app.workspace.togglePlay();
    rig.run(100);
    CHECK(rig.app.heard.heard().position == PlayPosition{1, 0});
}

TEST_CASE("the selected row stays selected while the song moves on")
{
    PlayingRig rig({{0, 1}, {2}, {3, 4}});
    rig.tap(OrderSlot{0, 1});
    rig.runSteps(patternSteps);
    CHECK(rig.selected() == "2:2");
    CHECK(rig.selectedInView() == "2:2"); // An empty slot.
    rig.runSteps(patternSteps);
    CHECK(rig.selected() == "3:2");
}

TEST_CASE("a break in any row ends the column, and the strip counts the steps up to there")
{
    PlayingRig rig({9});
    rig.app.workspace.togglePlay();
    rig.open(withBreak(test::songWithColumns({{0, 1}, {2}}), 1, 8));
    rig.start();
    rig.runSteps(3);
    CHECK(rig.numberInView(0).playedSoFar == doctest::Approx(0.5f));
    rig.runSteps(5);
    CHECK(rig.heard() == PlayPosition{1, 0});
}

TEST_CASE("selecting a group while playing does not disturb the song")
{
    PlayingRig rig({0, 1, 2, 3});
    rig.selectGroup(2, 3);
    rig.runSteps(1);
    CHECK(rig.heard() == PlayPosition{0, 1});
    CHECK(rig.shown() == 0);
}

TEST_CASE("changes to the order are seen at once and heard when the column ends")
{
    PlayingRig rig({0, 1, 2});
    rig.tap(OrderSlot{0, 0});
    rig.runSteps(8);

    SUBCASE("a new pattern after the one that plays")
    {
        rig.press("New");
        CHECK(rig.boxesInView() == "00 03 01 02");
        CHECK(rig.shown() == 1);
        rig.runSteps(8);
        CHECK(rig.heard().place == 0);
        CHECK(rig.shown() == 1); // Still the new one, so that notes can go in while the old one plays on.
        rig.runSteps(patternSteps - 16);
        CHECK(rig.heard() == PlayPosition{1, 0});
    }
    SUBCASE("a dragged column")
    {
        rig.drag(2, 1);
        CHECK(rig.boxesInView() == "00 02 01");
        rig.runSteps(8);
        CHECK(rig.heard().place == 0);
        rig.runSteps(patternSteps - 16);
        CHECK(rig.heard() == PlayPosition{1, 0});
        CHECK(rig.shownPattern() == numbered(2));
    }
    SUBCASE("undo")
    {
        rig.press("New");
        rig.undo();
        CHECK(rig.boxesInView() == "00 01 02");
        rig.runSteps(patternSteps - 8);
        CHECK(rig.heard() == PlayPosition{1, 0});
    }
    SUBCASE("another number in the slot that plays")
    {
        rig.press("Higher pattern number");
        CHECK(rig.boxesInView() == "01 01 02");
        CHECK(rig.shownPattern() == numbered(1));
        rig.runSteps(8);
        CHECK(rig.heard().place == 0);
    }
}

TEST_CASE("the page and the marks stay on the column that plays when a drag moves it")
{
    struct Drag {
        std::vector<int> order;
        int playing, from, to;
        int after; // Where the column that plays stands then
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
            while (rig.heard().place != drag.playing || rig.heard().step != 0)
                rig.runSteps(1);
            rig.runSteps(stepsBefore);
            const auto pattern = rig.shownPattern();

            rig.drag(drag.from, drag.to);
            CHECK(rig.shown() == drag.after);
            rig.run(1); // A screen refresh in the same step
            CHECK(rig.shown() == drag.after);
            while (rig.heard().step < patternSteps - 1) {
                rig.runSteps(1);
                CHECK(rig.shown() == drag.after);
                CHECK(rig.shownPattern() == pattern);
                CHECK(workspace.isPlayheadShown());
                CHECK(rig.playingBoxes() == std::vector{drag.after});
            }
            rig.runSteps(1);
            CHECK(rig.shown() == (drag.after + 1) % 3);
            CHECK(workspace.isPlayheadShown());
        }
    }
}

TEST_CASE("deleting the column that plays shows the next one at once, and the old one plays on")
{
    PlayingRig rig({0, 1, 2});
    rig.runSteps(8);
    rig.press("Delete");
    CHECK(rig.boxesInView() == "01 02");
    CHECK(rig.shownPattern() == numbered(1));
    CHECK(rig.playingBoxes().empty()); // What plays is no longer in the song.
    rig.runSteps(8);
    CHECK_FALSE(rig.heard().place);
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
        rig.press("Clone");
    }
    SUBCASE("Paste clone")
    {
        rig.press("Paste group as clones");
    }
    CHECK(rig.order() == "01 00");
    CHECK(rig.run((patternSteps - 1) * rig.framesPerStep) == 0.0f); // The deleted one is empty, and plays to its end.
    CHECK(rig.run((noteStep + 1) * rig.framesPerStep) > 0.0f);
    CHECK(rig.heard().place == 0);
}

TEST_CASE("NEW can use the last free number while the deleted pattern that had it plays on")
{
    std::vector<test::ColumnNumbers> columns{{0}};
    for (int number = 1; number < mostPatterns; number += 3)
        columns.push_back({number, number + 1, number + 2});
    auto song = test::songWithColumns(columns);
    song.findPattern(numbered(0))->at({0, 0}) = Slot{}; // A number is free when nothing is in its pattern.
    PlayingRig rig({1});
    rig.app.workspace.togglePlay();
    rig.open(song);
    rig.tap(OrderSlot{0, 0});
    CHECK(rig.isGreyedOut("New"));
    rig.start();
    rig.press("Delete");
    CHECK_FALSE(rig.isGreyedOut("New"));
}

TEST_CASE("after the column that played was deleted, the one that took its place plays")
{
    PlayingRig rig({0, 1, 2});
    rig.press("Delete");
    rig.runSteps(patternSteps);
    CHECK(rig.heard() == PlayPosition{0, 0});
}

TEST_CASE("after the column that plays was deleted, the next one stays on screen")
{
    PlayingRig rig({0, 1, 2});
    rig.press("Delete");
    rig.runSteps(2);
    CHECK(rig.shownPattern() == numbered(1));
}

TEST_CASE("a new pattern stays on screen when a drag shifts the column that plays")
{
    PlayingRig rig({0, 1, 2});
    rig.tap(OrderSlot{0, 0});
    rig.press("New");
    rig.drag(3, 0);
    CHECK(rig.boxesInView() == "02 00 03 01");
    CHECK(rig.shownPattern() == numbered(3));
    rig.runSteps(2);
    CHECK(rig.shownPattern() == numbered(3));
}

TEST_CASE("the strip keeps the playing column in view until the person scrolls away")
{
    std::vector<int> numbers;
    for (int number = 0; number < 40; ++number)
        numbers.push_back(number);
    SongRig rig(numbers);
    for (int number = 0; number < 40; ++number) // Two steps for each, so that the test is quick.
        REQUIRE(rig.app.editor.apply(setSlot(number, {0, 2}, PatternBreak{})).ok());
    rig.deliverChanges();
    rig.app.workspace.togglePlay();
    rig.run(SongRig::framesPerStep / 2);

    const auto playUntil = [&](int place) {
        while (rig.app.heard.heard().position.place != place)
            rig.runSteps(1);
    };
    for (int place = 1; place < 40; ++place) {
        playUntil(place);
        CHECK(rig.strip.isInView(place));
        CHECK(rig.strip.isInView(place + 1));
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

    rig.tap(OrderSlot{25, 1}); // An empty slot. What NEW will fill stays in view.
    playUntil(39);
    CHECK(rig.selected() == "26:2");
    CHECK(rig.strip.isInView(25));

    rig.press("Scroll back");
    REQUIRE_FALSE(rig.strip.isInView(25));
    rig.tap(16);
    playUntil(16);
    playUntil(18);
    CHECK(rig.strip.isInView(18));
    CHECK(rig.strip.isInView(19));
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
        places.push_back(rig.heard().place.value_or(-1));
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
        const bool isLooped = rig.numberInView(place).span == songs::NumberFace::Span::loop;
        CHECK(isLooped == (place == 1 || place == 2));
    }
    CHECK(placesHeard(rig, 5) == std::vector{1, 2, 1, 2, 1});
}

TEST_CASE("a tap on an empty slot leaves the group that loops, and a tap on a pattern outside ends it")
{
    PlayingRig rig({0, 1, 2, 3});
    rig.selectGroup(0, 1);
    rig.app.workspace.setLooping(true);
    rig.tap(OrderSlot{3, 1});
    CHECK(rig.selected() == "4:2");
    CHECK(rig.app.workspace.group() == PlaceRange{0, 1});
    CHECK(placesHeard(rig, 4) == std::vector{0, 1, 0, 1});

    rig.tap(OrderSlot{3, 0});
    CHECK_FALSE(rig.app.workspace.group());
    rig.runSteps(1);
    CHECK(placesHeard(rig, 2) == std::vector{3, 3});
}

TEST_CASE("playing out of a group leaves DELETE for the group")
{
    PlayingRig rig({0, 1, 2, 3, 4});
    rig.selectGroup(1, 2);
    auto& remove = test::find(rig.area, "Delete");
    CHECK(remove.getButtonText() == "DELETE 2-3");
    while (rig.shown() != 3)
        rig.runSteps(1);
    CHECK(remove.getButtonText() == "DELETE 2-3");
    rig.press("Delete");
    CHECK(rig.order() == "00 03 04");
}

TEST_CASE("a tap on an empty slot outside a group keeps DELETE for the green frame when playback enters the group")
{
    PlayingRig rig({{0}, {1, 2}, {3, 4}, {5}});
    rig.selectGroup(1, 2);
    auto& remove = test::find(rig.area, "Delete");
    CHECK(remove.getButtonText() == "DELETE 2-3");
    rig.app.workspace.togglePlay(); // While the song plays, the screen would stay at this slot.
    rig.tap(OrderSlot{0, 1});
    CHECK(remove.getButtonText() == "DELETE");
    rig.start();
    while (rig.shown() != 1)
        rig.runSteps(1);
    CHECK(remove.getButtonText() == "DELETE");
    CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
    rig.press("Delete");
    CHECK(rig.order() == "00 01 03/04 05");
    CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
}

TEST_CASE("DELETE in a group that playback has entered takes out one pattern, and then nothing")
{
    PlayingRig rig({{0}, {1, 2}, {3, 4}, {5}});
    rig.selectGroup(1, 2);
    rig.app.workspace.togglePlay();
    rig.tap(OrderSlot{0, 1});
    rig.start();
    while (rig.shown() != 1)
        rig.runSteps(1);
    rig.press("Delete");
    CHECK(rig.order() == "00 01 03/04 05");
    CHECK(test::find(rig.area, "Delete").getButtonText() == "DELETE");
    CHECK(rig.isGreyedOut("Delete")); // The frame is on the slot that is empty now.
}

TEST_CASE("Loop repeats the column on screen when no group is selected")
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
    rig.tap(OrderSlot{0, 0});
    rig.press("New");
    REQUIRE(rig.order() == "00 02 01");
    CHECK(placesHeard(rig, 3) == std::vector{0, 1, 1});
}

TEST_CASE("Loop skips a column in the group that has a break on step 1")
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

    SUBCASE("a tapped column that begins with a break, while another one loops")
    {
        rig.open(withBreak(songPlaying({0, 1, 2}), 1, 0));
        rig.app.workspace.setLooping(true);
        rig.start();
        rig.tap(1);
    }
    SUBCASE("a group of such columns")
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

TEST_CASE("a tap on a column that is deleted before the step ends says that playback went on")
{
    PlayingRig rig({0, 1, 2});
    Messages said(rig.app.workspace);
    rig.tap(2);
    rig.press("Delete");
    REQUIRE(rig.order() == "00 01");
    rig.runSteps(1);
    CHECK(rig.heard() == PlayPosition{0, 1});
    CHECK(said.all.size() == 1);
}

TEST_CASE("a tapped column is followed when an edit moves it before the step ends")
{
    PlayingRig rig({0, 0, 0, 1, 2});
    rig.tap(3);
    REQUIRE(rig.app.workspace.change(removeFromOrder(1)));
    rig.deliverChanges();
    rig.runSteps(1);
    CHECK(rig.heard() == PlayPosition{2, 1});
}
