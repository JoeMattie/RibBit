#include "Rig.h"

#include "core/edit/SongCommands.h"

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

} // namespace iconsequence::test
