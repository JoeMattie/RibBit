#include "core/edit/Take.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/edit/tests/PatternText.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;

namespace {

Song songWith(const std::vector<std::string>& rows)
{
    Song song = songOf(drawn(patternWithNumber(0), rows));
    song.instruments.resize(3); // The letters use so many.
    return song;
}

/// A take over one pattern that comes round again and again. Notes are the letters of PatternText.h, and those with
/// glide lose it, so the tests play only a, c, e and so on.
struct Looping {
    explicit Looping(const std::vector<std::string>& rows)
        : editor(songWith(rows)), steps(static_cast<int>(rows.front().size()))
    {
        before = pattern();
        editor.beginGroup();
    }

    /// Goes on until the playhead has come to this many steps in all.
    void reach(std::uint32_t visit)
    {
        while (newest < visit) {
            const int step = static_cast<int>(newest % static_cast<std::uint32_t>(steps));
            take.reach({++newest, editor.song().order.at(0).identity, step});
        }
    }

    bool press(char letter, std::uint32_t visit, int track = 0) { return take.press(track, noteFor(letter), visit); }

    std::vector<std::string> pattern(int tracks = 1) const
    {
        return textOf(editor.song().patterns.at(0), {.track = 0, .step = 0, .tracks = tracks, .steps = steps});
    }

    Editor editor;
    int steps;
    std::vector<std::string> before;
    std::uint32_t newest = 0;
    Take take{editor, [this](const Command& command) { return editor.apply(command).ok(); }};
};

using Rows = std::vector<std::string>;

} // namespace

TEST_CASE("a note on the step that plays is written at once, and its stop too")
{
    // Example C of the spec: held from step 7 to step 2 of the next pass.
    Looping loop{{"........"}};
    loop.reach(7);
    CHECK(loop.press('a', 7));
    CHECK(loop.pattern() == Rows{"......a."});
    loop.reach(10);
    CHECK(loop.take.release(10) == 10);
    CHECK(loop.pattern() == Rows{".-....a."});
}

TEST_CASE("a note and a stop for the next step wait until that begins")
{
    // Example B of the spec: a loop of two steps, and both the key and the release count for step 2.
    Looping loop{{".."}};
    loop.reach(1);
    CHECK(loop.press('a', 2));
    CHECK(loop.take.release(2) == 3);
    CHECK(loop.pattern() == Rows{".."});
    loop.reach(2);
    CHECK(loop.pattern() == Rows{".a"});
    loop.reach(3);
    CHECK(loop.pattern() == Rows{"-a"});
    loop.reach(9);
    CHECK(loop.pattern() == Rows{"-a"});
}

TEST_CASE("a note is never lost to its own stop")
{
    // Example A of the spec: a loop of one step.
    Looping loop{{"."}};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    CHECK(loop.take.release(2) == 2);
    loop.reach(5);
    CHECK(loop.pattern() == Rows{"a"});
}

TEST_CASE("the shortest note is one step long")
{
    Looping loop{{"...."}};
    loop.reach(2);
    CHECK(loop.press('a', 2));
    CHECK(loop.take.release(2) == 3);
    CHECK(loop.pattern() == Rows{".a.."});
    loop.reach(3);
    CHECK(loop.pattern() == Rows{".a-."});
}

TEST_CASE("what one hears can be some steps behind the engine")
{
    Looping loop{{"......e."}};
    loop.reach(5);
    CHECK(loop.press('a', 2));
    CHECK(loop.pattern() == Rows{".a....e."});
    loop.reach(7);
    CHECK(loop.take.release(4) == 4);
    CHECK(loop.pattern() == Rows{".a.-..e."});
}

TEST_CASE("an old note stays unless the new one lands on it")
{
    Looping loop{{"..a..c.."}};
    loop.reach(2);
    CHECK(loop.press('e', 2));
    loop.reach(4);
    loop.take.release(4); // The note on step 3 has ended the new one.
    CHECK(loop.pattern() == Rows{".ea..c.."});
    loop.reach(6);
    CHECK(loop.press('g', 6));
    CHECK(loop.pattern() == Rows{".ea..g.."});
}

TEST_CASE("a stop that is there already does for the new note as well")
{
    // Example D of the spec, up to its second pass.
    Looping loop{{"........"}};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    loop.reach(4);
    loop.take.release(4);
    CHECK(loop.pattern() == Rows{"a..-...."});
    loop.reach(11);
    CHECK(loop.press('c', 11));
    loop.reach(12);
    loop.take.release(12);
    CHECK(loop.pattern() == Rows{"a.c-...."});
}

TEST_CASE("a stop that waits gives way to the next note")
{
    Looping loop{{"...."}};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    loop.take.release(1);
    CHECK(loop.press('c', 2));
    loop.reach(2);
    CHECK(loop.pattern() == Rows{"ac.."});
    loop.take.release(2);
    loop.reach(3);
    CHECK(loop.pattern() == Rows{"ac-."});
}

TEST_CASE("a second key on the same row takes over, and the first gets no stop")
{
    Looping loop{{"....g..."}};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    loop.reach(3);
    CHECK(loop.press('c', 3));
    CHECK(loop.pattern() == Rows{"a.c.g..."});

    SUBCASE("and is let go")
    {
        loop.reach(4);
        loop.take.release(4);
        CHECK(loop.pattern() == Rows{"a.c-g..."});
    }
    SUBCASE("and meets an old note, as the first would")
    {
        loop.reach(6);
        loop.take.release(6);
        CHECK(loop.pattern() == Rows{"a.c.g..."});
    }
    SUBCASE("and a third one lands on an old note, as the first would")
    {
        loop.reach(5);
        CHECK(loop.press('e', 5));
        CHECK(loop.pattern() == Rows{"a.c.e..."});
        loop.reach(6);
        loop.take.release(6);
        CHECK(loop.pattern() == Rows{"a.c.e-.."});
    }
    loop.editor.endGroup();
    loop.editor.undo();
    CHECK(loop.pattern() == loop.before);
    CHECK_FALSE(loop.editor.canUndo());
}

TEST_CASE("of two keys for the same step, the later one is written")
{
    Looping loop{{"...."}};
    loop.reach(1);

    SUBCASE("while the first is held")
    {
        CHECK(loop.press('a', 1));
        CHECK(loop.press('c', 1));
    }
    SUBCASE("while the stop of the first waits")
    {
        CHECK(loop.press('a', 1));
        loop.take.release(1);
        CHECK(loop.press('c', 1));
    }
    loop.take.release(1);
    loop.reach(4);
    CHECK(loop.pattern() == Rows{"c-.."});
}

TEST_CASE("of two keys that wait for the same step, the later one is written")
{
    Looping loop{{"...."}};
    loop.reach(1);
    CHECK(loop.press('a', 2));
    CHECK(loop.press('c', 2));
    loop.take.release(2);
    loop.reach(4);
    CHECK(loop.pattern() == Rows{".c-."});
}

TEST_CASE("a key on another row writes nothing while the first is held")
{
    Looping loop{{"....", "a..."}};
    loop.reach(1);
    CHECK(loop.press('c', 1));
    CHECK_FALSE(loop.press('e', 1, 1));
    loop.reach(3);
    loop.take.release(3);
    CHECK(loop.pattern(2) == Rows{"c.-.", "a..."});
    CHECK(loop.press('e', 3, 1));
    CHECK(loop.pattern(2) == Rows{"c.-.", "a.e."});
}

TEST_CASE("a note of the same take is not replaced")
{
    Looping loop{{"...."}};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    loop.reach(2);
    loop.take.release(2);
    loop.reach(5);

    SUBCASE("on the step that plays")
    {
        CHECK_FALSE(loop.press('c', 5));
    }
    SUBCASE("on a step that is still to come")
    {
        loop.reach(8);
        CHECK(loop.press('c', 9)); // Nobody knows yet where that is.
        loop.reach(9);
        loop.take.release(9);
    }
    loop.reach(12);
    CHECK(loop.pattern() == Rows{"a-.."});
}

TEST_CASE("a note that has met a glide gets no stop")
{
    Looping loop{{"..b....."}};
    loop.reach(1);
    CHECK(loop.press('a', 1));
    loop.reach(5);
    loop.take.release(5);
    loop.reach(8);
    CHECK(loop.pattern() == Rows{"a.b....."});
}

TEST_CASE("after a jump, nothing more is written for the keys so far")
{
    Looping loop{{"........"}};
    loop.reach(1);

    SUBCASE("a note that waits")
    {
        CHECK(loop.press('a', 2));
        loop.take.dropKeys();
        loop.reach(4);
        CHECK(loop.pattern() == Rows{"........"});
    }
    SUBCASE("a stop that waits")
    {
        CHECK(loop.press('a', 1));
        loop.take.release(1);
        loop.take.dropKeys();
        loop.reach(4);
        CHECK(loop.pattern() == Rows{"a......."});
    }
    SUBCASE("a key that is held")
    {
        CHECK(loop.press('a', 1));
        loop.take.dropKeys();
        loop.reach(4);
        CHECK(loop.take.release(4) == 4);
        CHECK(loop.pattern() == Rows{"a......."});
    }
    CHECK(loop.press('c', loop.newest));
}

TEST_CASE("a note finds its step after the song has changed")
{
    Looping loop{{"........"}};
    loop.reach(2);

    SUBCASE("another pattern stands before it now")
    {
        REQUIRE(loop.editor.apply(addPatternAfter({0, 0})).ok());
        REQUIRE(loop.editor.apply(moveInOrder(0, 1)).ok());
        CHECK(loop.press('a', 2));
        CHECK(loop.pattern() == Rows{".a......"});
    }
    SUBCASE("a break stands on the step now")
    {
        REQUIRE(loop.editor.apply(setSlot(0, {0, 1}, PatternBreak{})).ok());
        CHECK_FALSE(loop.press('a', 2));
        CHECK(loop.pattern() == Rows{".|......"});
    }
    SUBCASE("the step is gone")
    {
        loop.take.reach({3, std::nullopt, 0});
        CHECK_FALSE(loop.press('a', 3));
        CHECK(loop.pattern() == Rows{"........"});
    }
}

TEST_CASE("a note stores the key without glide")
{
    Looping loop{{".."}};
    loop.reach(1);
    Note note = noteFor('b');
    REQUIRE(note.glide);
    CHECK(loop.take.press(0, note, 1));
    note.glide = false;
    CHECK(slotAt(loop.editor.song(), loop.editor.song().order.at(0), {0, 0}) == Slot{note});
}
