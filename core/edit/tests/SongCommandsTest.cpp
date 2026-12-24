#include "core/edit/SongCommands.h"
#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/tests/PatternText.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <climits>
#include <cstdint>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

/// The id of the pattern that is shown with this number.
PatternId numbered(int number)
{
    return PatternId{static_cast<std::uint32_t>(lowestPatternId) + static_cast<std::uint32_t>(number)};
}

/// The song strip as text, such as "00 01 01".
std::string strip(const Editor& editor)
{
    std::string text;
    for (const PatternId id : editor.song().order) {
        const std::string number = std::to_string(shownNumber(id));
        text += (text.empty() ? "" : " ") + std::string(number.size() < 2 ? "0" : "") + number;
    }
    return text;
}

/// A song that plays these pattern numbers. Each pattern holds one note, with a pitch of its own.
Editor playing(const std::vector<int>& numbers)
{
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (int number = 0; number <= std::ranges::max(numbers); ++number) {
        song.patterns.push_back(drawn(numbered(number), {std::string(1, static_cast<char>('a' + number % 26))}));
        song.nextPatternId = numbered(number + 1);
    }
    for (const int number : numbers)
        song.order.push_back(numbered(number));
    return Editor{song};
}

const Pattern& pattern(const Editor& editor, int number)
{
    return *editor.song().findPattern(numbered(number));
}

bool holdsNothing(const Editor& editor, int number)
{
    return pattern(editor, number) == drawn(numbered(number), {});
}

bool isCopy(const Editor& editor, int copy, int original)
{
    return copy != original && pattern(editor, copy).slots == pattern(editor, original).slots;
}

void checkRefused(Editor& editor, const Command& command)
{
    const auto before = editor.snapshot();
    CHECK_FALSE(editor.check(command).ok());
    const Status status = editor.apply(command);
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::refused);
    CHECK_FALSE(status.error().message.empty());
    CHECK(editor.snapshot() == before);
    CHECK_FALSE(editor.canUndo());
}

} // namespace

TEST_CASE("the first pattern is shown as 00 and the last as 99")
{
    CHECK(shownNumber(makeNewSong().order.at(0)) == 0);
    CHECK(shownNumber(highestPatternId) == 99);
}

TEST_CASE("a new pattern is empty, gets the lowest free number and plays where it was added")
{
    Editor editor = playing({0, 1, 1});
    REQUIRE(editor.apply(addPattern(1)).ok());
    CHECK(strip(editor) == "00 02 01 01");
    CHECK(holdsNothing(editor, 2));
    REQUIRE(editor.apply(addPattern(4)).ok());
    REQUIRE(editor.apply(addPattern(0)).ok());
    CHECK(strip(editor) == "04 00 02 01 01 03");
}

TEST_CASE("a new pattern takes over a number only when nothing would be lost")
{
    Editor editor = playing({0, 1, 2});
    // 01 still holds a note after it leaves the song, so it is not free.
    REQUIRE(editor.apply(removeFromOrder(1)).ok());
    REQUIRE(editor.apply(addPattern(2)).ok());
    CHECK(strip(editor) == "00 02 03");
    CHECK_FALSE(holdsNothing(editor, 1));

    // 03 is empty, but it plays. Once it no longer does, it is free.
    REQUIRE(editor.apply(addPattern(3)).ok());
    CHECK(strip(editor) == "00 02 03 04");
    REQUIRE(editor.apply(removeFromOrder(2)).ok());
    REQUIRE(editor.apply(addPattern(3)).ok());
    CHECK(strip(editor) == "00 02 04 03");
}

TEST_CASE("the patterns stay sorted by number, wherever they play")
{
    Editor editor = playing({0, 1});
    REQUIRE(editor.apply(setInOrder(0, numbered(60))).ok());
    REQUIRE(editor.apply(setInOrder(1, numbered(40))).ok());
    REQUIRE(editor.apply(addPattern(0)).ok());
    CHECK(strip(editor) == "02 60 40");
    CHECK(std::ranges::is_sorted(editor.song().patterns, {}, &Pattern::id));
}

TEST_CASE("a copy has the same notes and a life of its own")
{
    Editor editor = playing({0, 1});
    REQUIRE(editor.apply(copyPattern(numbered(0), 1)).ok());
    CHECK(strip(editor) == "00 02 01");
    CHECK(isCopy(editor, 2, 0));
    REQUIRE(editor.apply(clearSlots(numbered(2), SlotRect::wholePattern())).ok());
    CHECK(holdsNothing(editor, 2));
    CHECK_FALSE(holdsNothing(editor, 0));
}

TEST_CASE("a pattern can play several times, and an edit is heard at each of them")
{
    Editor editor = playing({0, 1});
    REQUIRE(editor.apply(insertInOrder(2, numbered(1))).ok());
    CHECK(strip(editor) == "00 01 01");
    CHECK(editor.song().patterns.size() == 2);
}

TEST_CASE("taking a position out keeps the pattern")
{
    Editor editor = playing({0, 1, 2, 3});
    REQUIRE(editor.apply(removeFromOrder(1, 2)).ok());
    CHECK(strip(editor) == "00 03");
    CHECK(editor.song().patterns.size() == 4);
    REQUIRE(editor.apply(setInOrder(1, numbered(2))).ok());
    CHECK(strip(editor) == "00 02");
    CHECK_FALSE(holdsNothing(editor, 2));
}

TEST_CASE("the last position cannot be taken out")
{
    Editor one = playing({0});
    checkRefused(one, removeFromOrder(0));
    Editor three = playing({0, 1, 2});
    checkRefused(three, removeFromOrder(0, 3));
    CHECK(three.apply(removeFromOrder(0, 2)).ok());
    CHECK(strip(three) == "02");
}

TEST_CASE("removing a pattern removes every place it plays")
{
    Editor editor = playing({0, 1, 0, 2, 0});
    REQUIRE(editor.apply(removePattern(numbered(0))).ok());
    CHECK(strip(editor) == "01 02");
    CHECK(editor.song().findPattern(numbered(0)) == nullptr);
    editor.undo();
    CHECK(strip(editor) == "00 01 00 02 00");

    Editor alone = playing({1, 1});
    checkRefused(alone, removePattern(numbered(1)));
}

TEST_CASE("a moved position ends up where it was dropped, and the others shift")
{
    struct Move {
        int from;
        int to;
        std::string expected;
    };
    const Move moves[] = {
        {0, 3, "01 02 03 00"},
        {3, 0, "03 00 01 02"},
        {1, 2, "00 02 01 03"},
        {2, 1, "00 02 01 03"},
        {2, 2, "00 01 02 03"},
    };
    for (const Move& move : moves) {
        Editor editor = playing({0, 1, 2, 3});
        REQUIRE(editor.apply(moveInOrder(move.from, move.to)).ok());
        CHECK(strip(editor) == move.expected);
        CHECK(editor.canUndo() == (move.from != move.to));
    }
}

TEST_CASE("choosing a number that is not used yet gives an empty pattern")
{
    Editor editor = playing({0, 1});
    REQUIRE(editor.apply(setInOrder(1, numbered(99))).ok());
    CHECK(strip(editor) == "00 99");
    CHECK(holdsNothing(editor, 99));
    REQUIRE(editor.apply(setInOrder(1, numbered(50))).ok());
    REQUIRE(editor.apply(setInOrder(1, numbered(1))).ok());
    CHECK_FALSE(holdsNothing(editor, 1));
    CHECK(strip(editor) == "00 01");
}

TEST_CASE("numbers above 99 cannot be chosen, unless the song already has them")
{
    Editor editor = playing({0});
    checkRefused(editor, setInOrder(0, numbered(100)));
    checkRefused(editor, setInOrder(0, PatternId{0}));

    Song song = makeNewSong();
    song.patterns.push_back(drawn(numbered(500), {"a"}));
    song.nextPatternId = numbered(501);
    Editor opened{song};
    CHECK(opened.apply(setInOrder(0, numbered(500))).ok());
}

TEST_CASE("a group can be pasted as the same patterns")
{
    Editor editor = playing({0, 1, 2});
    REQUIRE(editor.apply(insertGroupInOrder(1, {numbered(1), numbered(1), numbered(2)})).ok());
    CHECK(strip(editor) == "00 01 01 02 01 02");
    CHECK(editor.song().patterns.size() == 3);
}

TEST_CASE("a group can be pasted as copies, with one copy of each pattern")
{
    Editor editor = playing({0, 1, 1, 2});
    REQUIRE(editor.apply(copyGroup({numbered(1), numbered(1), numbered(2)}, 4)).ok());
    CHECK(strip(editor) == "00 01 01 02 03 03 04");
    CHECK(isCopy(editor, 3, 1));
    CHECK(isCopy(editor, 4, 2));
    editor.undo();
    CHECK(strip(editor) == "00 01 01 02");
    CHECK(editor.song().patterns.size() == 3);
}

TEST_CASE("copies of empty patterns do not share a number")
{
    Editor editor;
    REQUIRE(editor.apply(addPattern(1)).ok());
    REQUIRE(editor.apply(copyGroup({numbered(0), numbered(1)}, 2)).ok());
    CHECK(strip(editor) == "00 01 02 03");
}

TEST_CASE("an empty group cannot be pasted")
{
    Editor editor;
    checkRefused(editor, insertGroupInOrder(0, {}));
    checkRefused(editor, copyGroup({}, 0));
}

TEST_CASE("the song stops growing at 500 positions, and a group fits completely or not at all")
{
    Editor editor = playing(std::vector<int>(mostPositions - 1, 0));
    checkRefused(editor, insertGroupInOrder(0, {numbered(0), numbered(0)}));
    checkRefused(editor, copyGroup({numbered(0), numbered(0)}, 0));
    REQUIRE(editor.apply(insertInOrder(0, numbered(0))).ok());
    editor = playing(std::vector<int>(mostPositions, 0));
    checkRefused(editor, insertInOrder(0, numbered(0)));
    checkRefused(editor, addPattern(0));
    checkRefused(editor, copyPattern(numbered(0), 0));
}

TEST_CASE("when all 100 numbers are in use, only repeating still works")
{
    std::vector<int> numbers(99);
    for (int number = 0; number < 99; ++number)
        numbers[number] = number;
    Editor editor = playing(numbers);
    checkRefused(editor, copyGroup({numbered(0), numbered(1)}, 99));
    REQUIRE(editor.apply(addPattern(99)).ok());

    numbers.push_back(99);
    editor = playing(numbers);
    checkRefused(editor, addPattern(0));
    checkRefused(editor, copyPattern(numbered(0), 0));
    CHECK(editor.apply(insertInOrder(0, numbered(99))).ok());
}

TEST_CASE("places and patterns that do not exist are refused")
{
    Editor editor = playing({0, 1});
    const PatternId gone = numbered(77);
    for (const int place : {-1, 3, INT_MAX, INT_MIN}) {
        checkRefused(editor, addPattern(place));
        checkRefused(editor, copyPattern(numbered(0), place));
        checkRefused(editor, insertInOrder(place, numbered(0)));
        checkRefused(editor, insertGroupInOrder(place, {numbered(0)}));
        checkRefused(editor, copyGroup({numbered(0)}, place));
    }
    for (const int count : {-1, 0, 3, INT_MAX, INT_MIN})
        checkRefused(editor, removeFromOrder(0, count));
    for (const int place : {-1, 2, INT_MAX, INT_MIN}) {
        checkRefused(editor, removeFromOrder(place));
        checkRefused(editor, moveInOrder(place, 0));
        checkRefused(editor, moveInOrder(0, place));
        checkRefused(editor, setInOrder(place, numbered(0)));
    }
    checkRefused(editor, removePattern(gone));
    checkRefused(editor, copyPattern(gone, 0));
    checkRefused(editor, insertInOrder(0, gone));
    checkRefused(editor, insertGroupInOrder(0, {numbered(0), gone}));
    checkRefused(editor, copyGroup({numbered(0), gone}, 0));
}

TEST_CASE("asking whether a change is allowed changes nothing")
{
    Editor editor = playing({0});
    int changes = 0;
    editor.onChange = [&] { ++changes; };
    const auto before = editor.snapshot();
    CHECK(editor.check(addPattern(1)).ok());
    CHECK_FALSE(editor.check(removeFromOrder(0)).ok());
    CHECK(editor.snapshot() == before);
    CHECK(changes == 0);
}

TEST_CASE("name, tempo, shuffle and track volume")
{
    Editor editor;
    REQUIRE(editor.apply(renameSong("Night bus")).ok());
    REQUIRE(editor.apply(setTempo(Tempo{Tempo::highest})).ok());
    REQUIRE(editor.apply(setShuffle(Shuffle{67})).ok());
    REQUIRE(editor.apply(setTrackVolume(7, Volume{0})).ok());
    CHECK(editor.song().name == "Night bus");
    CHECK(editor.song().tempo == Tempo{280});
    CHECK(editor.song().shuffle == Shuffle{67});
    CHECK(editor.song().tracks.at(7).volume == Volume{0});
    CHECK(editor.song().tracks.at(6).volume == Volume{80});
    CHECK_FALSE(editor.check(setTrackVolume(-1, Volume{50})).ok());
    CHECK_FALSE(editor.check(setTrackVolume(8, Volume{50})).ok());
}
