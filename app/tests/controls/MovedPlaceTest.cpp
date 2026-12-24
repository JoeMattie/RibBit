#include "Rig.h"

#include "core/edit/SongCommands.h"

#include <random>

namespace iconsequence::test {
namespace {

constexpr PatternId a{1};
constexpr PatternId b{2};
constexpr PatternId c{3};
constexpr int stepsPerPlace = 4;

int placeAfterMove(int place, int from, int to)
{
    if (place == from)
        return to;
    if (from < place && place <= to)
        return place - 1;
    return to <= place && place < from ? place + 1 : place;
}

/// Plays short patterns in this order.
struct PlacesRig : Rig {
    explicit PlacesRig(const std::vector<PatternId>& order)
    {
        Song song = makeNewSong();
        song.patterns.clear();
        for (const PatternId id : {a, b, c}) {
            Pattern pattern{.id = id};
            pattern.at({0, stepsPerPlace}) = PatternBreak{};
            song.patterns.push_back(pattern);
        }
        song.order.assign(order.begin(), order.end());
        REQUIRE(workspace.openSong(song).ok());
        deliverChanges();
    }

    PatternId patternAt(int place) const { return app.editor.song().order.at(static_cast<std::size_t>(place)); }
    int placeCount() const { return static_cast<int>(app.editor.song().order.size()); }

    void playFrom(int place)
    {
        workspace.showPattern(patternAt(place), place);
        workspace.togglePlay();
        runSteps(1);
        run(100);
        checkWatched(place);
    }

    void moveOnly(int from, int to) { REQUIRE(workspace.change(moveInOrder(from, to))); }

    /// As a drag in the song strip does it.
    void moveAndShow(int from, int to)
    {
        const int place = placeAfterMove(workspace.shownOrderIndex().value(), from, to);
        moveOnly(from, to);
        workspace.showPattern(patternAt(place), place);
    }

    void checkWatched(int place)
    {
        CHECK(workspace.shownOrderIndex() == place);
        CHECK(workspace.shownPatternId() == patternAt(place));
        CHECK(workspace.playhead().orderIndex == place);
        CHECK(workspace.isPlayheadShown());
    }

    /// At once, while the ears still get the place under its old number, and until the pattern ends.
    void checkWatchedToItsEnd(int place)
    {
        checkWatched(place);
        run(0);
        checkWatched(place);
        for (int step = 2; step < stepsPerPlace; ++step) {
            runSteps(1);
            checkWatched(place);
        }
    }

    Workspace& workspace = app.workspace;
};

void checkEveryMove(const std::vector<PatternId>& order, void (*move)(PlacesRig&, int from, int to))
{
    const int count = static_cast<int>(order.size());
    for (int playing = 0; playing < count; ++playing)
        for (int from = 0; from < count; ++from)
            for (int to = 0; to < count; ++to) {
                INFO("place ", playing, " plays, ", from, " goes to ", to);
                PlacesRig rig(order);
                rig.playFrom(playing);
                move(rig, from, to);
                const int place = placeAfterMove(playing, from, to);
                rig.checkWatchedToItsEnd(place);
                if (place + 1 == count)
                    continue;
                rig.runSteps(1);
                rig.checkWatched(place + 1);
            }
}

} // namespace

TEST_CASE("the page stays on the place that plays when a drag in the song strip moves it or another one")
{
    for (const auto& order : {std::vector{a, b, c}, std::vector{a, a, b}})
        checkEveryMove(order, [](PlacesRig& rig, int from, int to) { rig.moveAndShow(from, to); });
}

TEST_CASE("the page stays on the place that plays when a command moves it and shows nothing itself")
{
    for (const auto& order : {std::vector{a, b, c}, std::vector{a, a, b}}) {
        checkEveryMove(order, [](PlacesRig& rig, int from, int to) { rig.moveOnly(from, to); });
        checkEveryMove(order, [](PlacesRig& rig, int from, int to) {
            REQUIRE(rig.app.editor.apply(moveInOrder(from, to)).ok());
            rig.deliverChanges();
        });
    }
}

TEST_CASE("undo and redo of a move keep the page on the place that plays, also among like patterns")
{
    for (const auto& order : {std::vector{a, b, c}, std::vector{a, a, b}, std::vector{a, a, a}})
        for (const int playing : {0, 1, 2}) {
            INFO("place ", playing, " plays, order of ", static_cast<int>(order[1]), static_cast<int>(order[2]));
            PlacesRig rig(order);
            rig.playFrom(playing);
            rig.moveAndShow(0, 2);
            const int moved = placeAfterMove(playing, 0, 2);
            rig.workspace.undo();
            rig.checkWatched(playing);
            rig.run(0);
            rig.checkWatched(playing);
            rig.workspace.redo();
            rig.checkWatchedToItsEnd(moved);
        }
}

TEST_CASE("undo of a delete keeps the page on the place that plays, and not on the like one that comes back")
{
    PlacesRig rig({a, a, b});
    REQUIRE(rig.workspace.change(removeFromOrder(0)));
    rig.playFrom(0); // This was the second one.
    rig.workspace.undo();
    rig.checkWatchedToItsEnd(1);
    rig.runSteps(1);
    rig.checkWatched(2);
}

TEST_CASE("the page follows into the next like pattern after a move that was undone before anybody heard it")
{
    PlacesRig rig({a, a, b});
    rig.playFrom(0);
    rig.moveAndShow(2, 0);
    rig.workspace.undo();
    rig.checkWatchedToItsEnd(0);
    rig.runSteps(1);
    rig.checkWatched(1);
}

TEST_CASE("the page stays on the place that plays when it is moved twice before the first move is heard")
{
    PlacesRig rig({a, b, c});
    rig.playFrom(0);
    SUBCASE("in the song strip")
    {
        rig.moveAndShow(0, 2);
        rig.moveAndShow(2, 1);
    }
    SUBCASE("by commands alone")
    {
        rig.moveOnly(0, 2);
        rig.moveOnly(2, 1);
    }
    rig.checkWatchedToItsEnd(1);
}

TEST_CASE("with loop on, the place that plays goes on looping where it was moved to")
{
    PlacesRig rig({a, b, c});
    rig.workspace.setLooping(true);
    rig.playFrom(0);
    SUBCASE("in the song strip")
    {
        rig.moveAndShow(0, 1);
    }
    SUBCASE("by a command alone")
    {
        rig.moveOnly(0, 1);
    }
    rig.checkWatchedToItsEnd(1);
    rig.runSteps(1);
    rig.checkWatched(1);
}

TEST_CASE("a place that is only looked at does not follow the one that plays when that is moved")
{
    PlacesRig rig({a, b, c});
    rig.playFrom(0);
    rig.workspace.showPattern(b, 1);
    rig.moveAndShow(0, 2);
    CHECK(rig.workspace.shownPatternId() == b);
    CHECK(rig.workspace.shownOrderIndex() == 0);
    CHECK_FALSE(rig.workspace.isPlayheadShown());
}

TEST_CASE("while stopped, the playhead goes along with its place, and play carries on from it")
{
    PlacesRig rig({a, b, c});
    rig.app.toggles.set(Toggle::playFromPatternStart, false);
    rig.playFrom(0);
    rig.workspace.togglePlay();
    REQUIRE_FALSE(rig.workspace.isPlaying());
    rig.moveAndShow(0, 2);
    rig.checkWatched(2);
    CHECK(rig.workspace.playhead().step == 1);
    rig.workspace.togglePlay();
    rig.run(100);
    CHECK(rig.workspace.playhead() == PlayPosition{a, 2, 1});
    rig.checkWatched(2);
}

TEST_CASE("the page stays on the place that plays when it is moved right after play")
{
    PlacesRig rig({a, b, c});
    SUBCASE("with loop off") {}
    SUBCASE("with a group that loops")
    {
        rig.workspace.setLooping(true);
        rig.workspace.setGroup(PlaceRange{0, 1});
    }
    rig.workspace.togglePlay();
    rig.process(100);
    rig.moveAndShow(0, 2);
    rig.run(0);
    rig.checkWatched(2);
    rig.runSteps(1);
    rig.checkWatchedToItsEnd(2);
}

TEST_CASE("the next place stays on screen when the one that plays is deleted right after play")
{
    PlacesRig rig({a, b, c});
    rig.workspace.togglePlay();
    rig.process(100);
    REQUIRE(rig.workspace.change(removeFromOrder(0)));
    SUBCASE("before the engine knows") {}
    SUBCASE("after the engine knows")
    {
        rig.process(100);
    }
    rig.run(0);
    CHECK(rig.workspace.shownPatternId() == b);
    CHECK(rig.workspace.shownOrderIndex() == 0);
    rig.runSteps(1);
    CHECK(rig.workspace.shownPatternId() == b);
    CHECK(rig.workspace.shownOrderIndex() == 0);
}

TEST_CASE("the page goes to the place that plays when a drag in the grid ends after that place was moved")
{
    PlacesRig rig({a, b, c});
    rig.playFrom(0);
    rig.workspace.setDragging(true);
    rig.runSteps(stepsPerPlace - 1);
    REQUIRE(rig.workspace.playhead() == PlayPosition{b, 1, 0});
    rig.moveOnly(1, 2);
    rig.workspace.setDragging(false);
    rig.checkWatched(2);
    rig.runSteps(1);
    rig.checkWatchedToItsEnd(2);
}

TEST_CASE("undo of a delete while stopped brings the playhead back to its place, and play carries on from it")
{
    for (const auto& order : {std::vector{a, b, c}, std::vector{a, a, b}, std::vector{b, a, a}})
        for (const int place : {0, 1, 2}) {
            INFO("place ", place, " of ", static_cast<int>(order[0]), static_cast<int>(order[1]));
            PlacesRig rig(order);
            rig.app.toggles.set(Toggle::playFromPatternStart, false);
            rig.playFrom(place);
            rig.workspace.togglePlay();
            REQUIRE(rig.workspace.change(removeFromOrder(place)));
            rig.workspace.undo();
            rig.workspace.showPattern(order[static_cast<std::size_t>(place)], place);
            rig.checkWatched(place);
            rig.workspace.togglePlay();
            rig.run(100);
            CHECK(rig.workspace.playhead() == PlayPosition{order[static_cast<std::size_t>(place)], place, 1});
        }
}

TEST_CASE("undo of an edit that only the engine has carried out keeps the page")
{
    for (const auto& order : {std::vector{a, b, c}, std::vector{a, b, a}, std::vector{a, a, b}})
        for (const bool isDeleted : {false, true}) {
            INFO((isDeleted ? "deleted" : "moved"), " in an order that ends with ", static_cast<int>(order[2]));
            PlacesRig rig(order);
            rig.playFrom(0);
            REQUIRE(rig.workspace.change(isDeleted ? removeFromOrder(0) : moveInOrder(0, 2)));
            rig.process(100);
            rig.workspace.undo();
            rig.checkWatchedToItsEnd(0);
            rig.runSteps(1);
            rig.checkWatched(1);
        }
}

TEST_CASE("undo of a move that only the engine has carried out leaves another page alone")
{
    PlacesRig rig({a, b, c});
    rig.playFrom(0);
    rig.workspace.showPattern(b, 1);
    rig.moveAndShow(0, 2);
    rig.process(100);
    rig.workspace.undo();
    rig.workspace.showPattern(b, 1);
    for (const int frames : {0, 100, Rig::framesPerStep}) {
        rig.run(frames);
        CHECK(rig.workspace.shownPatternId() == b);
        CHECK(rig.workspace.shownOrderIndex() == 1);
    }
}

TEST_CASE("with loop on, undo and redo of a move keep the loop on the place that plays")
{
    PlacesRig rig({a, b, c});
    rig.workspace.setLooping(true);
    rig.playFrom(0);
    rig.moveOnly(0, 2);
    rig.process(100);
    rig.workspace.undo();
    rig.run(0);
    rig.checkWatched(0);
    rig.workspace.redo();
    rig.checkWatched(2);
    CHECK(rig.workspace.loopedPlaces() == PlaceRange{2, 2});
    rig.checkWatchedToItsEnd(2);
}

TEST_CASE("the page follows into the next like pattern after a move in the last step of the one before")
{
    struct Move {
        int from;
        int to;
        int next;
    };
    for (const Move move : {Move{1, 0, 1}, Move{0, 2, 0}}) {
        INFO("place ", move.from, " plays and goes to ", move.to);
        PlacesRig rig({a, a, a});
        rig.playFrom(move.from);
        rig.runSteps(stepsPerPlace - 2);
        REQUIRE(rig.workspace.playhead().step == stepsPerPlace - 1);
        rig.moveAndShow(move.from, move.to);
        rig.checkWatched(move.to);
        rig.runSteps(1);
        rig.checkWatchedToItsEnd(move.next);
    }
}

TEST_CASE("the page goes to a like place that is tapped right after a move")
{
    PlacesRig rig({a, a, b});
    rig.playFrom(0);
    rig.moveOnly(0, 1);
    rig.workspace.goToPlace(0);
    rig.runSteps(1);
    rig.checkWatched(0);
    rig.runSteps(1);
    rig.checkWatched(0);
    rig.runSteps(1);
    rig.checkWatched(1);
}

TEST_CASE("stop is safe when the last place was deleted between its start and its sound")
{
    PlacesRig rig({a, b, c});
    rig.playFrom(1);
    rig.process((stepsPerPlace - 1) * Rig::framesPerStep);
    REQUIRE(rig.workspace.change(removeFromOrder(2)));
    rig.run(0);
    rig.workspace.togglePlay();
    CHECK_FALSE(rig.workspace.isPlaying());
    CHECK(rig.app.editor.song().order.at(0).pattern == a);
}

TEST_CASE("after any edits, the playhead and the page are where the engine is as soon as that has caught up")
{
    constexpr int sessions = 100;
    constexpr int actions = 40;
    for (int session = 0; session < sessions; ++session) {
        std::mt19937 random(static_cast<unsigned>(session));
        const auto pick = [&random](int count) { return static_cast<int>(random() % static_cast<unsigned>(count)); };
        PlacesRig rig({a, a, b, a, c});
        Workspace& workspace = rig.workspace;
        rig.playFrom(0);
        bool wasGone = false; // Then the page need not follow until the next place plays.
        for (int action = 0; action < actions; ++action) {
            const int count = rig.placeCount();
            switch (pick(8)) {
            case 0:
            case 1:
                REQUIRE(workspace.change(moveInOrder(pick(count), pick(count))));
                break;
            case 2:
                if (count > 2)
                    REQUIRE(workspace.change(removeFromOrder(pick(count))));
                break;
            case 3:
                workspace.undo();
                break;
            case 4:
                workspace.redo();
                break;
            case 5:
                rig.process(1 + pick(Rig::framesPerStep));
                break;
            default:
                rig.run(1 + pick(Rig::framesPerStep));
                break;
            }
            wasGone = wasGone || !workspace.playhead().orderIndex;
            if (!rig.app.engine.settled())
                continue;
            rig.run(1);
            INFO("session ", session, ", action ", action);
            const Playhead truth = rig.app.engine.playhead();
            REQUIRE(workspace.isPlaying() == (truth.state == PlayState::playing));
            if (!workspace.isPlaying())
                break; // The song ends when its last place is taken out while that plays.
            CHECK(workspace.playhead() == truth.position);
            wasGone = !workspace.isPlayheadShown() && wasGone;
            CHECK((workspace.isPlayheadShown() || wasGone));
        }
    }
}

TEST_CASE("undo right after a change that nothing was told about yet keeps the page on the place that plays")
{
    PlacesRig rig({a, b, c});
    rig.playFrom(0);
    REQUIRE(rig.app.editor.apply(moveInOrder(0, 2)).ok());
    rig.workspace.undo();
    rig.checkWatchedToItsEnd(0);
}

} // namespace iconsequence::test
