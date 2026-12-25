// The song may change between a command and the callback that carries it out. A command then still means
// the place and the pattern that were on screen.

#include "core/playback/SongNames.h"
#include "synth/engine/LiveEngine.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int stepFrames = 6000; // At 120 beats a minute and 48,000 samples a second.

constexpr PatternId a{1};
constexpr PatternId b{2};
constexpr PatternId c{3};
constexpr PatternId x{4};

/// Four empty steps.
Pattern shortPattern(PatternId id)
{
    Pattern pattern;
    pattern.id = id;
    pattern.at({0, 4}) = PatternBreak{};
    return pattern;
}

struct Stage {
    explicit Stage(const std::vector<PatternId>& order)
    {
        engine.prepare(48000, 512);
        song = makeNewSong();
        song.patterns = {shortPattern(a), shortPattern(b), shortPattern(c), shortPattern(x)};
        song.order = inFirstRow(order);
        show();
    }

    /// Sends the song, as after an edit.
    void show()
    {
        REQUIRE_FALSE(findProblem(song));
        engine.setSong(std::make_shared<const Song>(song));
    }

    void run(int frames)
    {
        left.resize(static_cast<std::size_t>(frames));
        right.resize(static_cast<std::size_t>(frames));
        engine.process(left.data(), right.data(), frames);
    }

    void insertPlace(int place, PatternId pattern) { song.order.insert(song.order.begin() + place, Column::with(pattern)); }
    void erasePlace(int place) { song.order.erase(song.order.begin() + place); }
    PlayPosition position() const { return engine.playhead().position; }
    PlayState state() const { return engine.playhead().state; }

    LiveEngine engine;
    Song song;
    std::vector<float> left;
    std::vector<float> right;
};

} // namespace

TEST_CASE("a jump to a place that is deleted is refused once, in order")
{
    Stage stage({a, b});
    stage.engine.play({0, 0});
    stage.run(100);
    stage.engine.jumpTo({1, 2});
    stage.erasePlace(1);
    stage.show();
    stage.run(100);
    CHECK_FALSE(stage.engine.takeRefusedJump()); // Its time has not come yet.
    stage.run(stepFrames);
    CHECK(stage.position() == PlayPosition{0, 1});
    CHECK(stage.engine.takeRefusedJump());
    CHECK_FALSE(stage.engine.takeRefusedJump());
}

TEST_CASE("a jump goes to its place, also when another pattern stands there by then")
{
    Stage stage({a, b});
    stage.engine.play({0, 0});
    stage.run(100);
    stage.engine.jumpTo({1, 2});
    stage.song.patterns[1] = shortPattern(b); // Undo took the old one away, and a new one got its number.
    stage.show();
    stage.run(stepFrames);
    CHECK(stage.position() == PlayPosition{1, 2});
    CHECK_FALSE(stage.engine.takeRefusedJump());
}

TEST_CASE("a range that loops means the places on screen, also when they move before it counts")
{
    Stage stage({a, b});
    stage.engine.setOptions({.loopPattern = true, .group = PlaceRange{1, 1}});
    stage.engine.play({1, 0});
    stage.insertPlace(0, x);
    stage.show();
    stage.engine.setOptions({.loopPattern = true, .group = PlaceRange{2, 2}});
    stage.run(100);
    CHECK(stage.position() == PlayPosition{2, 0});
    stage.run(4 * stepFrames);
    CHECK(stage.position() == PlayPosition{2, 0});
}

TEST_CASE("a range shrinks to the end that is left")
{
    Stage stage({a, b, c});
    stage.engine.setOptions({.loopPattern = true, .group = PlaceRange{1, 2}});
    stage.erasePlace(1);
    stage.show();
    stage.engine.play({0, 0});
    stage.run(100);
    CHECK(stage.position() == PlayPosition{1, 0}); // The first place of the group.
    stage.run(4 * stepFrames);
    CHECK(stage.position() == PlayPosition{1, 0});
}

TEST_CASE("a range keeps every place that is left, whether the sound thread saw it before the edit or not")
{
    Stage stage({a, b, c, x});
    stage.engine.setOptions({.loopPattern = true, .group = PlaceRange{1, 3}});
    const auto placesPlayed = [&stage](int place) {
        stage.engine.play({place, 0});
        std::vector<int> played;
        for (int pattern = 0; pattern < 4; ++pattern) {
            stage.run(4 * stepFrames);
            played.push_back(stage.position().place.value_or(-1));
        }
        return played;
    };
    SUBCASE("seen before") { stage.run(100); }
    SUBCASE("not seen before") {}

    SUBCASE("the first one is deleted")
    {
        stage.erasePlace(1);
        stage.show();
        CHECK(placesPlayed(1) == std::vector{1, 2, 1, 2});
    }
    SUBCASE("the last one is deleted")
    {
        stage.erasePlace(3);
        stage.show();
        CHECK(placesPlayed(1) == std::vector{1, 2, 1, 2});
    }
    SUBCASE("both ends are deleted, one after the other")
    {
        stage.erasePlace(1);
        stage.show();
        stage.erasePlace(2);
        stage.show();
        CHECK(placesPlayed(1) == std::vector{1, 1, 1, 1});
    }
    SUBCASE("the middle one moves behind the last")
    {
        std::swap(stage.song.order[2], stage.song.order[3]);
        stage.show();
        CHECK(placesPlayed(1) == std::vector{1, 2, 3, 1});
    }
}

TEST_CASE("play starts at the first place that is left of a range, also when it was pressed just before the deletion")
{
    Stage stage({a, b, c, x});
    const auto loop = [&stage](PlaceRange range) { stage.engine.setOptions({.loopPattern = true, .group = range}); };
    PlayPosition start{1, 0};
    SUBCASE("one is deleted")
    {
        loop({1, 3});
        stage.engine.play({0, 0}); // Outside the range, so it starts at the first place of the range.
        stage.erasePlace(1);
        stage.show();
    }
    SUBCASE("two are deleted, one after the other")
    {
        loop({1, 3});
        stage.engine.play({0, 0});
        stage.erasePlace(1);
        stage.show();
        stage.erasePlace(1);
        stage.show();
        start = {1, 0};
    }
    SUBCASE("another range follows")
    {
        loop({1, 3});
        stage.engine.play({0, 0});
        stage.erasePlace(1);
        stage.show();
        loop({0, 0});
    }
    SUBCASE("play was meant for the range before")
    {
        loop({0, 0});
        stage.engine.play({3, 0});
        loop({1, 3});
        stage.erasePlace(1);
        stage.show();
        start = {0, 0};
    }
    stage.run(100);
    CHECK(stage.position() == start);
}

TEST_CASE("play counts what edits before the next callback bring into a range, whenever it was pressed")
{
    Stage stage({a, b, c, x});
    stage.engine.setOptions({.loopPattern = true, .group = PlaceRange{2, 3}});
    stage.run(100);
    const Song before = stage.song;
    int pressedAfter = 0; // This many edits.
    SUBCASE("before both edits") {}
    SUBCASE("between them") { pressedAfter = 1; }
    SUBCASE("after both") { pressedAfter = 2; }

    const Identity wanted = before.order[1].identity;
    const auto playIfPressedNow = [&](int edits) {
        if (edits == pressedAfter)
            stage.engine.play({findPlace(stage.song.order, wanted), 2});
    };
    playIfPressedNow(0);
    std::swap(stage.song.order[1], stage.song.order[2]); // Now it is in the range, which keeps its first and last place.
    stage.show();
    playIfPressedNow(1);
    stage.song = before; // Undo makes it the first place of the range.
    stage.show();
    playIfPressedNow(2);
    stage.run(100);
    CHECK(stage.position() == PlayPosition{1, 2});
}

TEST_CASE("play never takes another place with the same pattern")
{
    Stage stage({a, b, a, c});
    stage.engine.play({0, 0});
    stage.song.order[0].at(0) = x;
    stage.show();
    stage.run(100);
    CHECK(stage.state() == PlayState::playing);
    CHECK(stage.position().place == 0);
    stage.run(4 * stepFrames);
    CHECK(stage.position() == PlayPosition{1, 0});
}

TEST_CASE("play from a place that is gone starts nothing and says so once")
{
    Stage stage({a, b, a, c});
    SUBCASE("while stopped")
    {
        stage.engine.play({0, 0});
        stage.erasePlace(0);
        stage.show();
        stage.run(100);
        CHECK(stage.state() == PlayState::stopped);
    }
    SUBCASE("while playing")
    {
        stage.engine.play({1, 0});
        stage.run(100);
        stage.engine.play({0, 0});
        stage.erasePlace(0);
        stage.show();
        stage.run(stepFrames);
        CHECK(stage.position() == PlayPosition{0, 1});
    }
    CHECK(stage.engine.takeRefusedJump());
    CHECK_FALSE(stage.engine.takeRefusedJump());
}

TEST_CASE("a play that was stopped before another song came is no refusal")
{
    Stage stage({a, b});
    stage.engine.play({0, 0});
    stage.engine.stop();
    stage.engine.setSong(std::make_shared<const Song>(makeNewSong()));
    stage.run(100);
    CHECK(stage.state() == PlayState::stopped);
    CHECK_FALSE(stage.engine.takeRefusedJump());
}

TEST_CASE("a tapped box is found where it is now")
{
    Stage stage({a, b, a, c});
    stage.engine.play({0, 0});
    stage.run(100);
    stage.engine.jumpToPlace(2);
    stage.insertPlace(0, x);
    stage.show();
    stage.run(stepFrames);
    CHECK(stage.position() == PlayPosition{3, 1});
    CHECK_FALSE(stage.engine.takeRefusedJump());
}

TEST_CASE("a tapped box that is gone is refused, also when the same pattern stands elsewhere")
{
    Stage stage({a, b, a, c});
    stage.engine.play({1, 0});
    stage.run(100);
    stage.engine.jumpToPlace(2);
    stage.erasePlace(2);
    stage.show();
    stage.run(stepFrames);
    CHECK(stage.position() == PlayPosition{1, 1});
    CHECK(stage.engine.takeRefusedJump());
}

TEST_CASE("a place that is not in the song on screen is refused")
{
    Stage stage({a, b});
    stage.engine.play({0, 0});
    stage.run(100);
    SUBCASE("a box") { stage.engine.jumpToPlace(2); }
    SUBCASE("a slot") { stage.engine.jumpTo({2, 0}); }
    stage.run(stepFrames);
    CHECK(stage.position() == PlayPosition{0, 1});
    CHECK(stage.engine.takeRefusedJump());
}
