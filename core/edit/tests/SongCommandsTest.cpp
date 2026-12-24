#include "core/edit/SongCommands.h"
#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/tests/PatternText.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <climits>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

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
        const std::string note(1, static_cast<char>('a' + number % 26));
        song.patterns.push_back(drawn(patternWithNumber(number), {note}));
        song.nextPatternId = patternWithNumber(number + 1);
    }
    for (const int number : numbers)
        song.order.push_back(patternWithNumber(number));
    return Editor{song};
}

const Pattern& pattern(const Editor& editor, int number)
{
    const Pattern* found = editor.song().findPattern(patternWithNumber(number));
    REQUIRE(found);
    return *found;
}

bool holdsNothing(const Editor& editor, int number)
{
    return pattern(editor, number) == drawn(patternWithNumber(number), {});
}

/// Every position of the song, as Copy remembers it.
std::vector<Pattern> copyAll(const Editor& editor)
{
    return copyPositions(editor.song(), 0, static_cast<int>(editor.song().order.size()));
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
    REQUIRE(editor.apply(setInOrder(0, patternWithNumber(60))).ok());
    REQUIRE(editor.apply(setInOrder(1, patternWithNumber(40))).ok());
    REQUIRE(editor.apply(addPattern(0)).ok());
    CHECK(strip(editor) == "02 60 40");
    CHECK(std::ranges::is_sorted(editor.song().patterns, {}, &Pattern::id));
}

TEST_CASE("a copy has the same notes and a life of its own")
{
    Editor editor = playing({0, 1});
    REQUIRE(editor.apply(copyPattern(patternWithNumber(0), 1)).ok());
    CHECK(strip(editor) == "00 02 01");
    CHECK(isCopy(editor, 2, 0));
    REQUIRE(editor.apply(clearSlots(patternWithNumber(2), SlotRect::wholePattern())).ok());
    CHECK(holdsNothing(editor, 2));
    CHECK_FALSE(holdsNothing(editor, 0));
}

TEST_CASE("a pattern can play several times, and an edit is heard at each of them")
{
    Editor editor = playing({0, 1});
    REQUIRE(editor.apply(insertInOrder(2, patternWithNumber(1))).ok());
    CHECK(strip(editor) == "00 01 01");
    CHECK(editor.song().patterns.size() == 2);
}

TEST_CASE("taking a position out keeps the pattern")
{
    Editor editor = playing({0, 1, 2, 3});
    REQUIRE(editor.apply(removeFromOrder(1, 2)).ok());
    CHECK(strip(editor) == "00 03");
    CHECK(editor.song().patterns.size() == 4);
    REQUIRE(editor.apply(setInOrder(1, patternWithNumber(2))).ok());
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

TEST_CASE("the reasons speak of positions, as the screen does")
{
    const auto reason = [](const Command& command) {
        const Status status = Editor{}.check(command);
        REQUIRE_FALSE(status.ok());
        return status.error().message;
    };
    CHECK(reason(removeFromOrder(0)) == "A song needs at least one position.");
    CHECK(reason(removePattern(patternWithNumber(0))) == "A song needs at least one position.");
    CHECK(reason(removeFromOrder(1)) == "There is no such position in the song.");
}

TEST_CASE("removing a pattern removes every place it plays")
{
    Editor editor = playing({0, 1, 0, 2, 0});
    REQUIRE(editor.apply(removePattern(patternWithNumber(0))).ok());
    CHECK(strip(editor) == "01 02");
    CHECK(editor.song().findPattern(patternWithNumber(0)) == nullptr);
    editor.undo();
    CHECK(strip(editor) == "00 01 00 02 00");

    Editor alone = playing({1, 1});
    checkRefused(alone, removePattern(patternWithNumber(1)));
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
    REQUIRE(editor.apply(setInOrder(1, patternWithNumber(99))).ok());
    CHECK(strip(editor) == "00 99");
    CHECK(holdsNothing(editor, 99));
    REQUIRE(editor.apply(setInOrder(1, patternWithNumber(50))).ok());
    REQUIRE(editor.apply(setInOrder(1, patternWithNumber(1))).ok());
    CHECK_FALSE(holdsNothing(editor, 1));
    CHECK(strip(editor) == "00 01");
}

TEST_CASE("numbers above 99 cannot be chosen, unless the song already has them")
{
    Editor editor = playing({0});
    checkRefused(editor, setInOrder(0, patternWithNumber(100)));
    checkRefused(editor, setInOrder(0, PatternId{0}));

    Song song = makeNewSong();
    song.patterns.push_back(drawn(patternWithNumber(500), {"a"}));
    song.nextPatternId = patternWithNumber(501);
    Editor opened{song};
    CHECK(opened.apply(setInOrder(0, patternWithNumber(500))).ok());
}

TEST_CASE("a group can be pasted as the same patterns")
{
    Editor editor = playing({0, 1, 2});
    const std::vector<PatternId> group{patternWithNumber(1), patternWithNumber(1), patternWithNumber(2)};
    REQUIRE(editor.apply(insertGroupInOrder(1, group)).ok());
    CHECK(strip(editor) == "00 01 01 02 01 02");
    CHECK(editor.song().patterns.size() == 3);
}

TEST_CASE("a group can be pasted as copies, with one copy of each pattern")
{
    Editor editor = playing({0, 1, 1, 2});
    REQUIRE(editor.apply(pasteAsCopies(copyPositions(editor.song(), 1, 3), 4)).ok());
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
    REQUIRE(editor.apply(pasteAsCopies(copyAll(editor), 2)).ok());
    CHECK(strip(editor) == "00 01 02 03");
}

TEST_CASE("a copied group stays as it was, whatever happens to its patterns")
{
    Editor editor = playing({0});
    REQUIRE(editor.apply(addPattern(1)).ok());
    const std::vector<Pattern> group = copyAll(editor);
    const Pattern first = pattern(editor, 0);
    const auto pasteAndCheck = [&] {
        const int end = static_cast<int>(editor.song().order.size());
        REQUIRE(editor.apply(pasteAsCopies(group, end)).ok());
        CHECK(editor.song().findPattern(editor.song().order.at(end))->slots == first.slots);
        CHECK(editor.song().findPattern(editor.song().order.at(end + 1))->slots == Pattern{}.slots);
    };

    // The empty 01 leaves the song, so the copy of 00 takes its number.
    REQUIRE(editor.apply(removeFromOrder(1)).ok());
    pasteAndCheck();
    CHECK(strip(editor) == "00 01 02");
    pasteAndCheck();
    CHECK(strip(editor) == "00 01 02 03 04");

    REQUIRE(editor.apply(clearSlots(patternWithNumber(0), SlotRect::wholePattern())).ok());
    pasteAndCheck();
    REQUIRE(editor.apply(removePattern(patternWithNumber(0))).ok());
    pasteAndCheck();
}

TEST_CASE("a clone that takes a copied number does not end up in the copy")
{
    Editor editor = playing({0});
    REQUIRE(editor.apply(addPattern(1)).ok());
    const std::vector<Pattern> group = copyPositions(editor.song(), 1, 1);
    REQUIRE(editor.apply(removeFromOrder(1)).ok());
    REQUIRE(editor.apply(copyPattern(patternWithNumber(0), 1)).ok());
    CHECK(strip(editor) == "00 01");
    CHECK(isCopy(editor, 1, 0));

    REQUIRE(editor.apply(pasteAsCopies(group, 2)).ok());
    CHECK(strip(editor) == "00 01 02");
    CHECK(holdsNothing(editor, 2));

    // Repeating is about the number, so it plays what 01 holds now.
    REQUIRE(editor.apply(insertGroupInOrder(3, {group.at(0).id})).ok());
    CHECK(strip(editor) == "00 01 02 01");
}

TEST_CASE("only positions that exist can be copied")
{
    const Editor editor = playing({0, 1});
    CHECK(copyPositions(editor.song(), 0, 2) == std::vector{pattern(editor, 0), pattern(editor, 1)});
    CHECK(copyPositions(editor.song(), 1, 1) == std::vector{pattern(editor, 1)});
    CHECK(copyPositions(editor.song(), -1, 1).empty());
    CHECK(copyPositions(editor.song(), 2, 1).empty());
    CHECK(copyPositions(editor.song(), 1, 2).empty());
    CHECK(copyPositions(editor.song(), 1, INT_MAX).empty());
    CHECK(copyPositions(editor.song(), 0, 0).empty());
    CHECK(copyPositions(editor.song(), 0, INT_MIN).empty());
}

TEST_CASE("a new pattern never takes the number of the one that is playing")
{
    // The empty 00 is still playing when its position is switched to 01.
    Editor editor = playing({0, 1});
    REQUIRE(editor.apply(clearSlots(patternWithNumber(0), SlotRect::wholePattern())).ok());
    REQUIRE(editor.apply(setInOrder(0, patternWithNumber(1))).ok());
    const auto before = editor.snapshot();
    const PatternId nowPlaying = patternWithNumber(0);

    REQUIRE(editor.apply(copyPattern(patternWithNumber(1), 0, nowPlaying)).ok());
    CHECK(strip(editor) == "02 01 01");
    CHECK(holdsNothing(editor, 0));
    editor = Editor{*before};
    REQUIRE(editor.apply(pasteAsCopies({pattern(editor, 1)}, 0, nowPlaying)).ok());
    CHECK(strip(editor) == "02 01 01");
    CHECK(holdsNothing(editor, 0));
    editor = Editor{*before};
    REQUIRE(editor.apply(addPattern(0, nowPlaying)).ok());
    CHECK(strip(editor) == "02 01 01");

    // It plays on for a moment after it was removed, too.
    editor = Editor{*before};
    REQUIRE(editor.apply(removePattern(patternWithNumber(0))).ok());
    REQUIRE(editor.apply(copyPattern(patternWithNumber(1), 0, nowPlaying)).ok());
    CHECK(strip(editor) == "02 01 01");

    // Once it has stopped, it is free.
    editor = Editor{*before};
    REQUIRE(editor.apply(copyPattern(patternWithNumber(1), 0)).ok());
    CHECK(strip(editor) == "00 01 01");
}

TEST_CASE("an empty group cannot be pasted")
{
    Editor editor;
    checkRefused(editor, insertGroupInOrder(0, {}));
    checkRefused(editor, pasteAsCopies({}, 0));
}

TEST_CASE("the song stops growing at 500 positions, and a group fits completely or not at all")
{
    Editor editor = playing(std::vector<int>(mostPositions - 1, 0));
    checkRefused(editor, insertGroupInOrder(0, {patternWithNumber(0), patternWithNumber(0)}));
    checkRefused(editor, pasteAsCopies(copyPositions(editor.song(), 0, 2), 0));
    REQUIRE(editor.apply(insertInOrder(0, patternWithNumber(0))).ok());
    editor = playing(std::vector<int>(mostPositions, 0));
    checkRefused(editor, insertInOrder(0, patternWithNumber(0)));
    checkRefused(editor, addPattern(0));
    checkRefused(editor, copyPattern(patternWithNumber(0), 0));
}

TEST_CASE("when all 100 numbers are in use, only repeating still works")
{
    std::vector<int> numbers(99);
    std::iota(numbers.begin(), numbers.end(), 0);
    Editor editor = playing(numbers);
    checkRefused(editor, pasteAsCopies(copyPositions(editor.song(), 0, 2), 99));
    REQUIRE(editor.apply(addPattern(99)).ok());

    numbers.push_back(99);
    editor = playing(numbers);
    checkRefused(editor, addPattern(0));
    checkRefused(editor, copyPattern(patternWithNumber(0), 0));
    CHECK(editor.apply(insertInOrder(0, patternWithNumber(99))).ok());
}

TEST_CASE("an opened song with 100 patterns gets no more, whatever their numbers")
{
    std::vector<int> numbers(99);
    std::iota(numbers.begin(), numbers.end(), 0);
    Song song = playing(numbers).song();
    song.patterns.push_back(drawn(patternWithNumber(500), {"a"}));
    song.nextPatternId = patternWithNumber(501);
    Editor editor{song};
    checkRefused(editor, addPattern(0));
    checkRefused(editor, copyPattern(patternWithNumber(0), 0));
    checkRefused(editor, pasteAsCopies(copyPositions(editor.song(), 0, 1), 0));
    checkRefused(editor, setInOrder(0, patternWithNumber(99)));

    // All that it has can still be played.
    CHECK(editor.apply(setInOrder(0, patternWithNumber(500))).ok());
    CHECK(editor.apply(insertInOrder(0, patternWithNumber(98))).ok());
    CHECK(editor.apply(insertGroupInOrder(0, {patternWithNumber(500), patternWithNumber(0)})).ok());

    // An empty pattern that does not play makes room, although a lower number was never used.
    std::erase_if(song.patterns, [](const Pattern& other) { return other.id == patternWithNumber(50); });
    std::erase(song.order, patternWithNumber(50));
    song.patterns.push_back(drawn(patternWithNumber(99), {}));
    editor = Editor{song};
    REQUIRE(editor.apply(addPattern(0)).ok());
    CHECK(editor.song().order.at(0) == patternWithNumber(99));
    CHECK(editor.song().patterns.size() == 100);
}

TEST_CASE("the patterns of an opened song can be in any order")
{
    Song song = makeNewSong();
    song.patterns = {drawn(PatternId{3}, {"c"}), drawn(PatternId{1}, {"a"})};
    song.order = {PatternId{3}, PatternId{1}};
    song.nextPatternId = PatternId{4};
    Editor editor{song};
    REQUIRE(editor.apply(addPattern(2)).ok());
    REQUIRE(editor.apply(copyPattern(PatternId{3}, 3)).ok());
    CHECK(editor.song().order == std::vector{PatternId{3}, PatternId{1}, PatternId{2}, PatternId{4}});

    // The old ones stay where they were, and a new one goes in front of the first higher number.
    std::vector<PatternId> stored;
    for (const Pattern& each : editor.song().patterns)
        stored.push_back(each.id);
    CHECK(stored == std::vector{PatternId{2}, PatternId{3}, PatternId{1}, PatternId{4}});
    CHECK(*editor.song().findPattern(PatternId{3}) == song.patterns.at(0));
    CHECK(*editor.song().findPattern(PatternId{1}) == song.patterns.at(1));
}

TEST_CASE("places and patterns that do not exist are refused")
{
    Editor editor = playing({0, 1});
    const PatternId gone = patternWithNumber(77);
    for (const int place : {-1, 3, INT_MAX, INT_MIN}) {
        checkRefused(editor, addPattern(place));
        checkRefused(editor, copyPattern(patternWithNumber(0), place));
        checkRefused(editor, insertInOrder(place, patternWithNumber(0)));
        checkRefused(editor, insertGroupInOrder(place, {patternWithNumber(0)}));
        checkRefused(editor, pasteAsCopies(copyAll(editor), place));
    }
    for (const int count : {-1, 0, 3, INT_MAX, INT_MIN})
        checkRefused(editor, removeFromOrder(0, count));
    for (const int place : {-1, 2, INT_MAX, INT_MIN}) {
        checkRefused(editor, removeFromOrder(place));
        checkRefused(editor, moveInOrder(place, 0));
        checkRefused(editor, moveInOrder(0, place));
        checkRefused(editor, setInOrder(place, patternWithNumber(0)));
    }
    checkRefused(editor, removePattern(gone));
    checkRefused(editor, copyPattern(gone, 0));
    checkRefused(editor, insertInOrder(0, gone));
    checkRefused(editor, insertGroupInOrder(0, {patternWithNumber(0), gone}));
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

TEST_CASE("one drag of the master fader is one undo step")
{
    Editor editor;
    editor.beginGroup();
    for (int percent = 99; percent >= 40; --percent)
        REQUIRE(editor.apply(setMasterVolume(Volume{percent})).ok());
    editor.endGroup();
    CHECK(editor.song().masterVolume == Volume{40});
    CHECK(editor.undo()->label == "Master volume");
    CHECK(editor.song().masterVolume == Volume{100});
    CHECK_FALSE(editor.canUndo());
    editor.redo();
    CHECK(editor.song().masterVolume == Volume{40});
}

TEST_CASE("texts, tempo, shuffle and volumes")
{
    Editor editor;
    REQUIRE(editor.apply(renameSong("Night bus")).ok());
    REQUIRE(editor.apply(setAuthor("Ada")).ok());
    REQUIRE(editor.apply(setComment("First take.\nNeeds a bass.")).ok());
    REQUIRE(editor.apply(setTempo(Tempo{Tempo::highest})).ok());
    REQUIRE(editor.apply(setShuffle(Shuffle{67})).ok());
    REQUIRE(editor.apply(setTrackVolume(7, Volume{0})).ok());
    CHECK(editor.song().name == "Night bus");
    CHECK(editor.song().author == "Ada");
    CHECK(editor.song().comment == "First take.\nNeeds a bass.");
    CHECK_FALSE(editor.check(setAuthor(std::string(longestAuthor + 1, 'a'))).ok());
    CHECK(editor.song().tempo == Tempo{280});
    CHECK(editor.song().shuffle == Shuffle{67});
    CHECK(editor.song().tracks.at(7).volume == Volume{0});
    CHECK(editor.song().tracks.at(6).volume == Volume{80});
    CHECK(editor.song().masterVolume == Volume{100});
    REQUIRE(editor.apply(setMasterVolume(Volume{35})).ok());
    CHECK(editor.song().masterVolume == Volume{35});
    CHECK(editor.song().tracks.at(7).volume == Volume{0});
    CHECK_FALSE(editor.check(setTrackVolume(-1, Volume{50})).ok());
    CHECK_FALSE(editor.check(setTrackVolume(8, Volume{50})).ok());
}
