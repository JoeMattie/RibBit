// How an effect of FX 1 to 8 stands there: on Insert, or on Send to Master, to four tracks or into another one of them.

#include "core/edit/Editor.h"
#include "core/edit/EffectGoalCommands.h"
#include "core/edit/MoveEffect.h"
#include "core/edit/SongCommands.h"
#include "core/model/Racks.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int fx(int number)
{
    return number - 1;
}

constexpr ToEffect intoFx(int number)
{
    return {fx(number)};
}

/// Reverbs in FX 1, 3 and 5, a delay in FX 2, a compressor in FX 4 and nothing behind them. FX 1 goes into FX 2.
Song songWithReverbIntoDelay()
{
    Song song = songWithFourPatterns();
    song.effects = {Reverb{}, Delay{}, Reverb{}, Compressor{}, Reverb{}};
    song.effectGoals.at(fx(1)) = intoFx(2);
    return song;
}

EffectGoals goals(std::vector<std::pair<int, int>> fromAndTo)
{
    EffectGoals all{};
    for (const auto& [from, to] : fromAndTo)
        all.at(fx(from)) = intoFx(to);
    return all;
}

void checkRefused(const Song& song, int place, const EffectGoal& goal, const std::string& why)
{
    const Status status = checkEffectGoal(song, place, goal);
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().message == why);
    Editor editor{song};
    CHECK_FALSE(editor.apply(setEffectGoal(place, goal)).ok());
    CHECK(editor.song() == song);
}

/// One Undo has to bring everything back, also what followed by itself.
void checkUndoneAtOnce(Editor& editor, const Song& before)
{
    REQUIRE(editor.undo());
    CHECK(editor.song() == before);
}

} // namespace

TEST_CASE("every effect of a new song goes to Master")
{
    CHECK(makeNewSong().effectGoals == EffectGoals{});
    CHECK(EffectGoal{} == EffectGoal{ToMaster{}});
}

TEST_CASE("a reverb goes into a delay and back to Master, each in one step")
{
    Song before = songWithReverbIntoDelay();
    before.effectGoals = {};
    Editor editor{before};
    CHECK(checkEffectGoal(before, fx(3), intoFx(2)).ok());
    REQUIRE(editor.apply(setEffectGoal(fx(3), intoFx(2))).ok());
    CHECK(editor.song().effectGoals == goals({{3, 2}}));
    REQUIRE(editor.apply(setEffectGoal(fx(3), ToMaster{})).ok());
    CHECK(editor.song() == before);
    CHECK(editor.undo()->label == "Send effect");
    CHECK(editor.song().effectGoals == goals({{3, 2}}));
    checkUndoneAtOnce(editor, before);
}

TEST_CASE("a reverb goes to four tracks, takes that along when it is dragged, and forgets it when it leaves FX 1 to 8")
{
    Song before = songWithReverbIntoDelay();
    before.effectGoals.at(fx(2)) = ToGroup{2};
    CHECK(findProblem(before) == std::nullopt);
    CHECK(groupAtTheEnd(before.effectGoals, fx(1)) == 2);
    CHECK(groupAtTheEnd(before.effectGoals, fx(3)) == std::nullopt);
    Editor editor{before};
    SUBCASE("set")
    {
        for (int group = 0; group < rowCount; ++group)
            CHECK(checkEffectGoal(before, fx(3), ToGroup{group}).ok());
        REQUIRE(editor.apply(setEffectGoal(fx(3), ToGroup{3})).ok());
        CHECK(editor.song().effectGoals.at(fx(3)) == EffectGoal{ToGroup{3}});
    }
    SUBCASE("dragged to another place")
    {
        REQUIRE(editor.apply(moveEffect(fx(2), fx(7))).ok());
        CHECK(editor.song().effectGoals.at(fx(1)) == EffectGoal{intoFx(7)});
        CHECK(editor.song().effectGoals.at(fx(7)) == EffectGoal{ToGroup{2}});
    }
    SUBCASE("dragged to Master")
    {
        REQUIRE(editor.apply(moveEffect(fx(2), firstPlaceOf(Rack::master))).ok());
        CHECK(editor.song().effectGoals == EffectGoals{});
    }
    SUBCASE("changed into another kind")
    {
        REQUIRE(editor.apply(setEffect(fx(2), Compressor{})).ok());
        CHECK(editor.song().effectGoals == EffectGoals{});
    }
    checkUndoneAtOnce(editor, before);
}

TEST_CASE("an effect goes to Master, to four tracks and into another one that is on Send, and nowhere else")
{
    const Song song = songWithReverbIntoDelay();
    for (const int place : {fx(6), firstPlaceOf(Rack::master), -1})
        checkRefused(song, place, intoFx(2), "There is no effect in this place of FX 1 to FX 8.");
    for (const int other : {fx(4), fx(6), firstPlaceOf(Rack::master), -1})
        checkRefused(
            song, fx(3), ToEffect{other}, "It can only go into an effect of FX 1 to FX 8 that is on Send.");
    for (const int group : {-1, rowCount})
        checkRefused(song, fx(3), ToGroup{group}, "There are only four times four tracks.");
}

TEST_CASE("a compressor stands on Insert until it is sent somewhere, and goes back in one step")
{
    const Song before = songWithReverbIntoDelay();
    CHECK_FALSE(isOnSend(before, fx(4)));
    CHECK(goalOf(before, fx(4)) == std::nullopt);
    CHECK(goalOf(before, fx(1)) == EffectGoal{intoFx(2)});
    Editor editor{before};
    for (const EffectGoal& goal : {EffectGoal{ToMaster{}}, EffectGoal{ToGroup{3}}, EffectGoal{intoFx(2)}}) {
        REQUIRE(editor.apply(setEffectGoal(fx(4), goal)).ok());
        CHECK(findProblem(editor.song()) == std::nullopt);
        CHECK(goalOf(editor.song(), fx(4)) == goal);
        checkUndoneAtOnce(editor, before);
    }
    REQUIRE(editor.apply(setEffectGoal(fx(4), ToMaster{})).ok());
    REQUIRE(editor.apply(setEffectGoal(fx(3), intoFx(4))).ok());
    const Song onSend = editor.song();
    CHECK(checkInsert(onSend, fx(4)).ok());
    REQUIRE(editor.apply(putOnInsert(fx(4))).ok());
    CHECK(editor.song() == before); // What went into it goes to Master.
    CHECK(editor.undo()->label == "Insert effect");
    CHECK(editor.song() == onSend);
}

TEST_CASE("a delay goes on Insert, what went into it goes to Master, and it comes back on Send in one step")
{
    const Song before = songWithReverbIntoDelay();
    Editor editor{before};
    CHECK(checkInsert(before, fx(2)).ok());
    REQUIRE(editor.apply(putOnInsert(fx(2))).ok());
    const Song onInsert = editor.song();
    CHECK(findProblem(onInsert) == std::nullopt);
    CHECK(goalOf(onInsert, fx(2)) == std::nullopt);
    CHECK(goalOf(onInsert, fx(1)) == EffectGoal{ToMaster{}});
    checkRefused(onInsert, fx(1), intoFx(2), "It can only go into an effect of FX 1 to FX 8 that is on Send.");
    SUBCASE("undone") { checkUndoneAtOnce(editor, before); }
    SUBCASE("on Send again")
    {
        REQUIRE(editor.apply(setEffectGoal(fx(2), ToGroup{1})).ok());
        CHECK(goalOf(editor.song(), fx(2)) == EffectGoal{ToGroup{1}});
        CHECK(editor.song().effectsTurnedAround == EffectSwitches{});
    }
    SUBCASE("dragged, it stays on Insert")
    {
        REQUIRE(editor.apply(moveEffect(fx(2), fx(8))).ok());
        CHECK(goalOf(editor.song(), fx(8)) == std::nullopt);
    }
    SUBCASE("another kind stands there as usual")
    {
        REQUIRE(editor.apply(setEffect(fx(2), Reverb{})).ok());
        CHECK(goalOf(editor.song(), fx(2)) == EffectGoal{ToMaster{}});
    }
}

TEST_CASE("an empty place cannot be put on Insert, and does not stand on Send")
{
    const Song song = songWithReverbIntoDelay();
    Editor editor{song};
    for (const int place : {fx(6), firstPlaceOf(Rack::master), -1}) {
        CHECK_FALSE(checkInsert(song, place).ok());
        CHECK_FALSE(editor.apply(putOnInsert(place)).ok());
    }
    CHECK(editor.song() == song);
    Song wrong = song;
    wrong.effectsTurnedAround.at(static_cast<std::size_t>(fx(6))) = true;
    CHECK(findProblem(wrong) != std::nullopt);
}

TEST_CASE("an effect on Send stays so in every place of FX 1 to 8, and is forgotten when it leaves or changes")
{
    Song before = songWithReverbIntoDelay();
    before.effectsTurnedAround.at(fx(4)) = true;
    before.effectGoals.at(fx(4)) = intoFx(2);
    before.effectGoals.at(fx(3)) = intoFx(4);
    REQUIRE(findProblem(before) == std::nullopt);
    Song usual = before;
    usual.effectsTurnedAround = {};
    usual.effectGoals = goals({{1, 2}});
    Editor editor{before};
    SUBCASE("dragged to an empty place")
    {
        REQUIRE(editor.apply(moveEffect(fx(4), fx(8))).ok());
        CHECK(goalOf(editor.song(), fx(8)) == EffectGoal{intoFx(2)});
        CHECK(goalOf(editor.song(), fx(3)) == EffectGoal{intoFx(8)});
        CHECK(goalOf(editor.song(), fx(4)) == std::nullopt);
    }
    SUBCASE("changed places with a reverb")
    {
        REQUIRE(editor.apply(moveEffect(fx(4), fx(3))).ok());
        CHECK(goalOf(editor.song(), fx(3)) == EffectGoal{intoFx(2)});
        CHECK(goalOf(editor.song(), fx(4)) == EffectGoal{intoFx(3)});
        CHECK(isUsuallyOnSend(editor.song().effects.at(fx(4))));
    }
    SUBCASE("dragged to Master")
    {
        REQUIRE(editor.apply(moveEffect(fx(4), firstPlaceOf(Rack::master))).ok());
        CHECK(editor.song().effectGoals == usual.effectGoals);
        CHECK(editor.song().effectsTurnedAround == usual.effectsTurnedAround);
    }
    SUBCASE("another kind in its place")
    {
        REQUIRE(editor.apply(setEffect(fx(4), Eq{})).ok());
        CHECK(editor.song().effectGoals == usual.effectGoals);
        CHECK(editor.song().effectsTurnedAround == usual.effectsTurnedAround);
    }
    SUBCASE("a preset, a slider and the switch leave it alone")
    {
        REQUIRE(editor.apply(chooseEffectPreset(fx(4), Compressor{.gain = CompressorGain{4}}, Identity{})).ok());
        CHECK(goalOf(editor.song(), fx(4)) == EffectGoal{intoFx(2)});
        REQUIRE(editor.undo());
        REQUIRE(editor.apply(switchEffect(fx(4), false)).ok());
        CHECK(goalOf(editor.song(), fx(4)) == EffectGoal{intoFx(2)});
    }
    CHECK(findProblem(editor.song()) == std::nullopt);
    checkUndoneAtOnce(editor, before);
}

TEST_CASE("effects never go in a circle, but many may go into the same one")
{
    Song song = songWithReverbIntoDelay();
    song.effectGoals = goals({{1, 2}, {2, 3}});
    checkRefused(song, fx(1), intoFx(1), "An effect cannot go into itself.");
    checkRefused(song, fx(2), intoFx(1), "FX 1 goes into this effect already.");
    checkRefused(song, fx(3), intoFx(2), "FX 2 goes into this effect already.");
    checkRefused(song, fx(3), intoFx(1), "FX 1 goes into this effect already.");
    CHECK(checkEffectGoal(song, fx(3), intoFx(5)).ok());
    CHECK(checkEffectGoal(song, fx(5), intoFx(2)).ok());
    CHECK(checkEffectGoal(song, fx(1), intoFx(3)).ok());
    CHECK(checkEffectGoal(song, fx(1), intoFx(2)).ok()); // As it is.
}

TEST_CASE("where an effect goes follows both of them when they are dragged inside FX 1 to 8")
{
    Song before = songWithReverbIntoDelay();
    before.effectGoals = goals({{1, 2}, {2, 5}, {3, 2}});
    Editor editor{before};

    SUBCASE("the goal to an empty place")
    {
        REQUIRE(editor.apply(moveEffect(fx(2), fx(7))).ok());
        CHECK(editor.song().effectGoals == goals({{1, 7}, {7, 5}, {3, 7}}));
    }
    SUBCASE("the effect to an empty place")
    {
        REQUIRE(editor.apply(moveEffect(fx(1), fx(8))).ok());
        CHECK(editor.song().effectGoals == goals({{8, 2}, {2, 5}, {3, 2}}));
    }
    SUBCASE("the two in a swap")
    {
        REQUIRE(editor.apply(moveEffect(fx(1), fx(2))).ok());
        CHECK(editor.song().effectGoals == goals({{2, 1}, {1, 5}, {3, 1}}));
    }
    const Song moved = editor.song();
    checkUndoneAtOnce(editor, before);
    CHECK(editor.redo());
    CHECK(editor.song() == moved);
}

TEST_CASE("an effect goes to Master when its goal goes, in the same step")
{
    Song before = songWithReverbIntoDelay();
    before.effectGoals = goals({{1, 2}, {2, 5}});
    before.masterEffects = {Reverb{}};
    Editor editor{before};

    SUBCASE("taken out")
    {
        REQUIRE(editor.apply(setEffect(fx(2), NoEffect{})).ok());
    }
    SUBCASE("another kind in its place")
    {
        REQUIRE(editor.apply(setEffect(fx(2), Reverb{})).ok());
    }
    SUBCASE("dragged to Master")
    {
        REQUIRE(editor.apply(moveEffect(fx(2), firstPlaceOf(Rack::master) + 1)).ok());
    }
    SUBCASE("changed places with an effect of Master")
    {
        REQUIRE(editor.apply(moveEffect(firstPlaceOf(Rack::master), fx(2))).ok());
    }
    CHECK(editor.song().effectGoals == EffectGoals{});
    checkUndoneAtOnce(editor, before);
}

TEST_CASE("neither a slider, nor a preset, nor the switch changes where an effect goes")
{
    const Song before = songWithReverbIntoDelay();
    Editor editor{before};
    for (const int place : {fx(1), fx(2)}) {
        REQUIRE(editor.apply(switchEffect(place, false)).ok());
        CHECK(editor.song().effectGoals == before.effectGoals);
    }
    REQUIRE(editor.apply(setEffect(fx(1), Reverb{.length = ReverbLength{4000}})).ok());
    REQUIRE(editor.apply(chooseEffectPreset(fx(2), Delay{.repeats = Repeats{60}}, Identity{})).ok());
    CHECK(editor.song().effectGoals == before.effectGoals);
}
