#include "core/edit/SongCommands.h"
#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/tests/PatternText.h"
#include "core/model/Racks.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <climits>
#include <cstdint>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

/// The id of the pattern that is shown with this number.
PatternId numbered(int number)
{
    return PatternId{static_cast<std::uint32_t>(lowestPatternId) + static_cast<std::uint32_t>(number)};
}

/// The playing order as text, such as "0 1 1". A place shows its rows from the top, as in "0/./2", without the
/// empty ones below the last pattern.
std::string strip(const Editor& editor)
{
    std::string text;
    for (const Column& column : editor.song().order) {
        text += text.empty() ? "" : " ";
        std::string gaps;
        for (int row = 0; row < rowCount; ++row) {
            const std::string line = row == 0 ? "" : "/";
            if (const auto& id = column.at(row)) {
                text += gaps + line + std::to_string(shownNumber(*id));
                gaps.clear();
            } else {
                gaps += line + ".";
            }
        }
    }
    return text;
}

Pattern withOneNote(int number)
{
    return drawn(numbered(number), {std::string(1, static_cast<char>('a' + number % 26))});
}

/// A song that plays these pattern numbers in the first row. Each pattern holds one note, with a pitch of its own.
Editor playing(const std::vector<int>& numbers)
{
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (int number = 0; number <= std::ranges::max(numbers); ++number)
        song.patterns.push_back(withOneNote(number));
    for (const int number : numbers)
        song.order.push_back(Column::with(numbered(number)));
    return Editor{song};
}

/// The same with all rows, as strip() writes them.
Editor laidOut(const std::string& strip)
{
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    int highest = 0;
    std::istringstream places(strip);
    for (std::string place; places >> place;) {
        std::istringstream rows(place);
        Column& column = song.order.emplace_back();
        int row = 0;
        for (std::string text; std::getline(rows, text, '/'); ++row) {
            if (text == ".")
                continue;
            column.at(row) = numbered(std::stoi(text));
            highest = std::max(highest, std::stoi(text));
        }
    }
    for (int number = 0; number <= highest; ++number)
        song.patterns.push_back(withOneNote(number));
    return Editor{song};
}

const Pattern& pattern(const Editor& editor, int number)
{
    const Pattern* found = editor.song().findPattern(numbered(number));
    REQUIRE(found);
    return *found;
}

bool holdsNothing(const Editor& editor, int number)
{
    return pattern(editor, number) == drawn(numbered(number), {});
}

/// Every position of the song, as Copy remembers it.
CopiedColumns copyAll(const Editor& editor)
{
    return copyPlaces(editor.song(), 0, static_cast<int>(editor.song().order.size()));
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

TEST_CASE("the first pattern is shown as 0 and the last as 999")
{
    CHECK(shownNumber(makeNewSong().order.at(0).at(0).value()) == 0);
    CHECK(shownNumber(highestPatternId) == 999);
}

TEST_CASE("a new pattern is empty, gets the lowest free number and goes right after the chosen slot")
{
    Editor editor = playing({0, 1, 1});
    REQUIRE(editor.apply(addPatternAfter({0, 0})).ok());
    CHECK(strip(editor) == "0 2 1 1");
    CHECK(holdsNothing(editor, 2));
    REQUIRE(editor.apply(addPatternAfter({3, 0})).ok());
    CHECK(strip(editor) == "0 2 1 1 3");
}

TEST_CASE("NEW, CLONE and REPEAT fill the empty slot to the right, or make a new column when it is taken")
{
    struct Result {
        OrderSlot slot;
        std::string added;
        std::string copied;
        std::string repeated;
    };
    const Result results[] = {
        // Empty to the right, in the same row.
        {{0, 1}, "0/1 2/4 3", "0/1 2/4 3", "0/1 2/1 3"},
        // Taken, so a new column comes in between, with nothing in the other rows.
        {{0, 0}, "0/1 4 2 3", "0/1 4 2 3", "0/1 0 2 3"},
        // The last place.
        {{2, 0}, "0/1 2 3 4", "0/1 2 3 4", "0/1 2 3 3"},
    };
    for (const Result& result : results) {
        CAPTURE(result.added);
        const Editor before = laidOut("0/1 2 3");
        const PatternId original = *before.song().order.at(result.slot.place).at(result.slot.row);

        Editor added = before;
        REQUIRE(added.apply(addPatternAfter(result.slot)).ok());
        CHECK(strip(added) == result.added);
        CHECK(holdsNothing(added, 4));

        Editor copied = before;
        REQUIRE(copied.apply(copyPattern(result.slot)).ok());
        CHECK(strip(copied) == result.copied);
        CHECK(isCopy(copied, 4, shownNumber(original)));

        Editor repeated = before;
        REQUIRE(repeated.apply(repeatPattern(result.slot)).ok());
        CHECK(strip(repeated) == result.repeated);
        CHECK(repeated.song().patterns == before.song().patterns);

        for (Editor* editor : {&added, &copied, &repeated}) {
            REQUIRE(editor->undo().has_value());
            CHECK(editor->song() == before.song());
            CHECK_FALSE(editor->canUndo());
        }
    }
}

TEST_CASE("a new pattern can come after an empty slot, but there is nothing to copy or repeat")
{
    Editor editor = laidOut("0/1 2");
    checkRefused(editor, copyPattern({1, 1}));
    checkRefused(editor, repeatPattern({1, 1}));
    REQUIRE(editor.apply(addPatternAfter({1, 3})).ok());
    CHECK(strip(editor) == "0/1 2 ./././3");
}

TEST_CASE("a new pattern can fill an empty slot, but not take the place of another one")
{
    Editor editor = laidOut("0 1");
    checkRefused(editor, addPatternIn({0, 0}));
    REQUIRE(editor.apply(addPatternIn({0, 2})).ok());
    CHECK(strip(editor) == "0/./2 1");
    CHECK(holdsNothing(editor, 2));
}

TEST_CASE("a new column has an empty pattern in each row, with numbers of their own")
{
    Editor editor = laidOut("0/1 2");
    REQUIRE(editor.apply(addColumn(1)).ok());
    CHECK(strip(editor) == "0/1 3/4/5/6 2");
    for (const int number : {3, 4, 5, 6})
        CHECK(holdsNothing(editor, number));
    REQUIRE(editor.apply(addColumn(3)).ok());
    CHECK(strip(editor) == "0/1 3/4/5/6 2 7/8/9/10");
    editor.undo();
    editor.undo();
    CHECK(strip(editor) == "0/1 2");
    CHECK(editor.song().patterns.size() == 3);
}

TEST_CASE("a copied column has new numbers and the same gaps, and patterns it shares stay shared")
{
    Editor editor = laidOut("0/./1/0 2");
    REQUIRE(editor.apply(copyColumn(0)).ok());
    CHECK(strip(editor) == "0/./1/0 3/./4/3 2");
    CHECK(isCopy(editor, 3, 0));
    CHECK(isCopy(editor, 4, 1));
    editor.undo();
    CHECK(strip(editor) == "0/./1/0 2");
    CHECK(editor.song().patterns.size() == 3);

    // REPEAT on a whole column.
    REQUIRE(editor.apply(insertInOrder(1, editor.song().order.at(0))).ok());
    CHECK(strip(editor) == "0/./1/0 0/./1/0 2");
    CHECK(editor.song().patterns.size() == 3);
}

TEST_CASE("DELETE empties a slot, and a column with nothing left in it goes away")
{
    Editor editor = laidOut("0/1 2 3");
    REQUIRE(editor.apply(removeFromColumn({0, 0})).ok());
    CHECK(strip(editor) == "./1 2 3");
    REQUIRE(editor.apply(removeFromColumn({1, 0})).ok());
    CHECK(strip(editor) == "./1 3");
    CHECK(editor.song().patterns.size() == 4); // The notes are kept.
    REQUIRE(editor.apply(removeFromColumn({0, 1})).ok());
    CHECK(strip(editor) == "3");
    CHECK(editor.check(removeFromColumn({0, 0})).error().message == "A song needs at least one pattern.");
    CHECK(editor.check(removeFromColumn({0, 1})).error().message == "There is no pattern here.");
    for (int step = 0; step < 3; ++step)
        REQUIRE(editor.undo().has_value());
    CHECK(strip(editor) == "0/1 2 3");
}

TEST_CASE("a dragged pattern moves onto an empty slot and swaps with another one, in any row")
{
    struct Drag {
        std::string before;
        OrderSlot from;
        OrderSlot to;
        std::string after;
        OrderSlot landed;
    };
    const Drag drags[] = {
        // Onto an empty slot.
        {"0/1 2 3", {0, 1}, {2, 1}, "0 2 3/1", {2, 1}},
        {"0/1 2 3", {0, 1}, {1, 3}, "0 2/././1 3", {1, 3}},
        {"0/1 2 3", {0, 1}, {0, 2}, "0/./1 2 3", {0, 2}},
        // Its column goes away with it.
        {"0 1 2", {0, 0}, {2, 1}, "1 2/0", {1, 1}},
        {"0 1 2", {2, 0}, {0, 1}, "0/2 1", {0, 1}},
        // Onto another pattern.
        {"0/1 2 3", {0, 1}, {2, 0}, "0/3 2 1", {2, 0}},
        {"0 1 2", {0, 0}, {2, 0}, "2 1 0", {2, 0}},
        {"0/1 2", {0, 0}, {0, 1}, "1/0 2", {0, 1}},
        // Past the last column.
        {"0/1 2", {0, 1}, {2, 1}, "0 2 ./1", {2, 1}},
        {"0/1 2", {1, 0}, {2, 2}, "0/1 ././2", {1, 2}},
    };
    for (const Drag& drag : drags) {
        CAPTURE(drag.before);
        CAPTURE(drag.after);
        Editor editor = laidOut(drag.before);
        const Song before = editor.song();
        const auto moved = before.order.at(drag.from.place).at(drag.from.row);
        REQUIRE(editor.apply(movePattern(drag.from, drag.to)).ok());
        CHECK(strip(editor) == drag.after);
        const OrderSlot landed = slotAfterMove(before, drag.from, drag.to);
        CHECK(landed == drag.landed);
        CHECK(editor.song().order.at(landed.place).at(landed.row) == moved);
        CHECK(editor.song().patterns == before.patterns);
        REQUIRE(editor.undo().has_value());
        CHECK(editor.song() == before);
        CHECK_FALSE(editor.canUndo());
    }
}

struct Copying {
    std::string before;
    OrderSlot from;
    OrderSlot to;
    std::string withNewNumber;
    std::string withSameNumber;
};

/// With a new number and with the same one. No pattern of the song is lost, and Undo and Redo go there and back.
void checkCopying(const Copying& copying, const std::function<Command(CopyOfPattern)>& command)
{
    for (const auto kind : {CopyOfPattern::withNewNumber, CopyOfPattern::withSameNumber}) {
        const bool isNew = kind == CopyOfPattern::withNewNumber;
        CAPTURE(copying.before);
        CAPTURE(isNew);
        Editor editor = laidOut(copying.before);
        const Song before = editor.song();
        REQUIRE(editor.apply(command(kind)).ok());
        CHECK(strip(editor) == (isNew ? copying.withNewNumber : copying.withSameNumber));
        const int original = shownNumber(*before.order.at(copying.from.place).at(copying.from.row));
        const int copy = shownNumber(*editor.song().order.at(copying.to.place).at(copying.to.row));
        CHECK(isCopy(editor, copy, original) == isNew);
        for (const Pattern& pattern : before.patterns) // Also one that has left its slot.
            CHECK(*editor.song().findPattern(pattern.id) == pattern);
        const Song after = editor.song();
        REQUIRE(editor.undo().has_value());
        CHECK(editor.song() == before);
        CHECK_FALSE(editor.canUndo());
        REQUIRE(editor.redo().has_value());
        CHECK(editor.song() == after);
    }
}

TEST_CASE("a pattern can be copied to any slot, and one that stands there leaves the slot but not the song")
{
    const Copying copies[] = {
        // Into an empty slot.
        {"0/1 2 3", {0, 1}, {2, 1}, "0/1 2 3/4", "0/1 2 3/1"},
        {"0/1 2 3", {2, 0}, {0, 3}, "0/1/./4 2 3", "0/1/./3 2 3"},
        // In place of another pattern, also of the only one in its column.
        {"0/1 2 3", {0, 1}, {1, 0}, "0/1 4 3", "0/1 1 3"},
        {"0/1 2", {0, 0}, {0, 1}, "0/3 2", "0/0 2"},
        // Behind the last column.
        {"0/1 2", {0, 1}, {2, 2}, "0/1 2 ././3", "0/1 2 ././1"},
        {"0", {0, 0}, {1, 0}, "0 1", "0 0"},
    };
    for (const Copying& copying : copies)
        checkCopying(copying, [&](auto kind) { return copyPatternTo(copying.from, copying.to, kind); });
}

TEST_CASE("a pattern can be copied into a column of its own, between two others or at either end")
{
    const Copying copies[] = {
        // Right after its own column, and right before it.
        {"0/1 2 3", {0, 1}, {1, 1}, "0/1 ./4 2 3", "0/1 ./1 2 3"},
        {"0/1 2 3", {1, 0}, {1, 2}, "0/1 ././4 2 3", "0/1 ././2 2 3"},
        // Further away, on either side.
        {"0/1 2 3", {0, 1}, {2, 0}, "0/1 2 4 3", "0/1 2 1 3"},
        {"0/1 2 3", {2, 0}, {1, 3}, "0/1 ./././4 2 3", "0/1 ./././3 2 3"},
        // As the first column, and as the last.
        {"0/1 2 3", {0, 0}, {0, 3}, "./././4 0/1 2 3", "./././0 0/1 2 3"},
        {"0/1 2", {0, 0}, {2, 1}, "0/1 2 ./3", "0/1 2 ./0"},
        {"0", {0, 0}, {0, 0}, "1 0", "0 0"},
    };
    for (const Copying& copying : copies)
        checkCopying(copying, [&](auto kind) { return copyPatternBetween(copying.from, copying.to, kind); });
}

TEST_CASE("a clone gets the automation notes too, and changing them in one leaves the other alone")
{
    Song song = laidOut("0/1 2").song();
    const Automation back{{{2, 5}, {.changes = {{"master.volume", 30.0}}, .glide = true}}};
    song.findPattern(numbered(1))->automation = back;
    Editor editor(std::move(song));
    REQUIRE(editor.apply(copyPattern({0, 1})).ok());
    CHECK(pattern(editor, 3).automation == back);
    CHECK(pattern(editor, 3).slots == pattern(editor, 1).slots);

    const Command changeTheClone{"Automation", 0, [](Song& changed) -> Status {
        changed.findPattern(numbered(3))->automation[{2, 5}].changes["master.volume"] = 70.0;
        return Done{};
    }};
    REQUIRE(editor.apply(changeTheClone).ok());
    CHECK(pattern(editor, 3).automation != back);
    CHECK(pattern(editor, 1).automation == back);

    // A clone that a song has no room for is refused as a whole.
    song = editor.song();
    for (int number = 0; number < 200; ++number) {
        const PatternId id = numbered(10 + number);
        Pattern& added = song.patterns.emplace_back(Pattern{.id = id});
        for (int slot = 0; slot < 100 && number * 100 + slot < mostAutomationNotes - 2; ++slot)
            added.automation[{slot / stepCount, slot % stepCount}];
        song.order.at(0).at(0) = id;
    }
    REQUIRE(findProblem(song) == std::nullopt);
    Editor full(song);
    CHECK(full.apply(copyPattern({0, 0})).error().message == "A song can have 20000 automation notes at most.");
    CHECK(full.song() == song);
}

TEST_CASE("a copy that goes right after its own column gives the same song as a clone that finds the next slot taken")
{
    const Editor before = laidOut("0/1/2/3 4/5/6/7");
    for (int row = 0; row < rowCount; ++row) {
        CAPTURE(row);
        Editor cloned = before, copied = before;
        REQUIRE(cloned.apply(copyPattern({0, row})).ok());
        REQUIRE(copied.apply(copyPatternBetween({0, row}, {1, row}, CopyOfPattern::withNewNumber)).ok());
        CHECK(strip(copied) == strip(cloned));
        CHECK(copied.song().patterns == cloned.song().patterns);
    }
}

TEST_CASE("the other columns stay the same ones when a copy comes in between")
{
    Editor editor = laidOut("0 1");
    const auto order = editor.song().order;
    REQUIRE(editor.apply(copyPatternBetween({1, 0}, {1, 0}, CopyOfPattern::withNewNumber)).ok());
    CHECK(editor.song().order.at(0).identity == order.at(0).identity);
    CHECK(editor.song().order.at(1).identity != order.at(1).identity);
    CHECK(editor.song().order.at(2).identity == order.at(1).identity);
}

TEST_CASE("an edit of a copy that was put into a slot leaves the original alone")
{
    Editor editor = laidOut("0 1");
    REQUIRE(editor.apply(copyPatternTo({0, 0}, {1, 1}, CopyOfPattern::withNewNumber)).ok());
    REQUIRE(editor.apply(clearSlots(1, SlotRect::wholeGrid())).ok());
    CHECK(holdsNothing(editor, 2));
    CHECK_FALSE(holdsNothing(editor, 0));
}

TEST_CASE("a pattern that is dropped where it was leaves nothing to undo")
{
    Editor editor = laidOut("0/1 2");
    REQUIRE(editor.apply(movePattern({0, 1}, {0, 1})).ok());
    REQUIRE(editor.apply(movePattern({1, 0}, {2, 0})).ok()); // It is the last one already.
    CHECK(strip(editor) == "0/1 2");
    CHECK_FALSE(editor.canUndo());
}

TEST_CASE("the columns that a drag leaves alone stay the same ones")
{
    Editor editor = laidOut("0 1 2");
    const auto order = editor.song().order;
    REQUIRE(editor.apply(movePattern({0, 0}, {2, 1})).ok());
    CHECK(editor.song().order.at(0).identity == order.at(1).identity);
    CHECK(editor.song().order.at(1).identity == order.at(2).identity);
}

TEST_CASE("a new pattern takes over a number only when nothing would be lost")
{
    Editor editor = playing({0, 1, 2});
    // 01 still holds a note after it leaves the song, so it is not free.
    REQUIRE(editor.apply(removeFromOrder(1)).ok());
    REQUIRE(editor.apply(addPatternAfter({1, 0})).ok());
    CHECK(strip(editor) == "0 2 3");
    CHECK_FALSE(holdsNothing(editor, 1));

    // 03 is empty, but it plays. Once it no longer does, it is free.
    REQUIRE(editor.apply(addPatternAfter({2, 0})).ok());
    CHECK(strip(editor) == "0 2 3 4");
    REQUIRE(editor.apply(removeFromOrder(2)).ok());
    REQUIRE(editor.apply(addPatternAfter({2, 0})).ok());
    CHECK(strip(editor) == "0 2 4 3");
}

TEST_CASE("the patterns stay sorted by number, wherever they play")
{
    Editor editor = playing({0, 1});
    REQUIRE(editor.apply(setInOrder({0, 0}, numbered(60))).ok());
    REQUIRE(editor.apply(setInOrder({1, 0}, numbered(40))).ok());
    REQUIRE(editor.apply(addPatternAfter({0, 0})).ok());
    CHECK(strip(editor) == "60 2 40");
    CHECK(std::ranges::is_sorted(editor.song().patterns, {}, &Pattern::id));
}

TEST_CASE("a copy has the same notes and a life of its own")
{
    Editor editor = playing({0, 1});
    REQUIRE(editor.apply(copyPattern({0, 0})).ok());
    CHECK(strip(editor) == "0 2 1");
    CHECK(isCopy(editor, 2, 0));
    REQUIRE(editor.apply(clearSlots(1, SlotRect::wholeGrid())).ok());
    CHECK(holdsNothing(editor, 2));
    CHECK_FALSE(holdsNothing(editor, 0));
}

TEST_CASE("a copy has the colour of its pattern, and a new pattern has none")
{
    Song song = playing({0, 1}).song();
    const OwnColour green{55, 201, 113};
    song.patterns.at(0).colour = green;
    Editor editor(song);
    REQUIRE(editor.apply(copyPattern({0, 0})).ok());
    CHECK(editor.song().findPattern(numbered(2))->colour == green);
    REQUIRE(editor.apply(pasteAsCopies(copyPlaces(editor.song(), 0, 1), 3)).ok());
    CHECK(editor.song().findPattern(numbered(3))->colour == green);
    REQUIRE(editor.apply(addPatternAfter({0, 0})).ok());
    CHECK_FALSE(editor.song().findPattern(numbered(4))->colour);
}

TEST_CASE("a pattern can play several times, and an edit is heard at each of them")
{
    Editor editor = playing({0, 1});
    REQUIRE(editor.apply(insertInOrder(2, Column::with(numbered(1)))).ok());
    CHECK(strip(editor) == "0 1 1");
    CHECK(editor.song().patterns.size() == 2);
}

TEST_CASE("taking a position out keeps the pattern")
{
    Editor editor = playing({0, 1, 2, 3});
    REQUIRE(editor.apply(removeFromOrder(1, 2)).ok());
    CHECK(strip(editor) == "0 3");
    CHECK(editor.song().patterns.size() == 4);
    REQUIRE(editor.apply(setInOrder({1, 0}, numbered(2))).ok());
    CHECK(strip(editor) == "0 2");
    CHECK_FALSE(holdsNothing(editor, 2));
}

TEST_CASE("the last position cannot be taken out")
{
    Editor one = playing({0});
    checkRefused(one, removeFromOrder(0));
    Editor three = playing({0, 1, 2});
    checkRefused(three, removeFromOrder(0, 3));
    CHECK(three.apply(removeFromOrder(0, 2)).ok());
    CHECK(strip(three) == "2");
}

TEST_CASE("the reasons speak of positions, as the screen does")
{
    const auto reason = [](const Command& command) {
        const Status status = playing({0}).check(command);
        REQUIRE_FALSE(status.ok());
        return status.error().message;
    };
    CHECK(reason(removeFromOrder(0)) == "A song needs at least one pattern.");
    CHECK(reason(removePattern(numbered(0))) == "A song needs at least one pattern.");
    CHECK(reason(removeFromOrder(1)) == "There is no such position in the song.");
}

TEST_CASE("removing a pattern removes every place it plays")
{
    Editor editor = playing({0, 1, 0, 2, 0});
    REQUIRE(editor.apply(removePattern(numbered(0))).ok());
    CHECK(strip(editor) == "1 2");
    CHECK(editor.song().findPattern(numbered(0)) == nullptr);
    editor.undo();
    CHECK(strip(editor) == "0 1 0 2 0");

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
        {0, 3, "1 2 3 0"},
        {3, 0, "3 0 1 2"},
        {1, 2, "0 2 1 3"},
        {2, 1, "0 2 1 3"},
        {2, 2, "0 1 2 3"},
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
    REQUIRE(editor.apply(setInOrder({1, 0}, numbered(99))).ok());
    CHECK(strip(editor) == "0 99");
    CHECK(holdsNothing(editor, 99));
    REQUIRE(editor.apply(setInOrder({1, 0}, numbered(50))).ok());
    REQUIRE(editor.apply(setInOrder({1, 0}, numbered(1))).ok());
    CHECK_FALSE(holdsNothing(editor, 1));
    CHECK(strip(editor) == "0 1");
}

TEST_CASE("only the numbers from 0 to 999 can be chosen")
{
    Editor editor = playing({0});
    checkRefused(editor, setInOrder({0, 0}, numbered(1000)));
    checkRefused(editor, setInOrder({0, 0}, PatternId{0}));
    CHECK(editor.check(setInOrder({0, 0}, numbered(1000))).error().message == "Pattern numbers go from 0 to 999.");
    CHECK(editor.apply(setInOrder({0, 0}, numbered(999))).ok());
}

TEST_CASE("a group can be pasted as the same patterns")
{
    Editor editor = playing({0, 1, 2});
    REQUIRE(editor.apply(insertGroupInOrder(1, inFirstRow({numbered(1), numbered(1), numbered(2)}))).ok());
    CHECK(strip(editor) == "0 1 1 2 1 2");
    CHECK(editor.song().patterns.size() == 3);
}

TEST_CASE("a group can be pasted as copies, with one copy of each pattern")
{
    Editor editor = playing({0, 1, 1, 2});
    REQUIRE(editor.apply(pasteAsCopies(copyPlaces(editor.song(), 1, 3), 4)).ok());
    CHECK(strip(editor) == "0 1 1 2 3 3 4");
    CHECK(isCopy(editor, 3, 1));
    CHECK(isCopy(editor, 4, 2));
    editor.undo();
    CHECK(strip(editor) == "0 1 1 2");
    CHECK(editor.song().patterns.size() == 3);
}

TEST_CASE("copies of empty patterns do not share a number")
{
    Editor editor{songWithFourPatterns()};
    REQUIRE(editor.apply(pasteAsCopies(copyAll(editor), 1)).ok());
    CHECK(strip(editor) == "0/1/2/3 4/5/6/7");
}

TEST_CASE("a copied group stays as it was, whatever happens to its patterns")
{
    Editor editor = playing({0});
    REQUIRE(editor.apply(addPatternAfter({0, 0})).ok());
    const CopiedColumns group = copyAll(editor);
    const Pattern first = pattern(editor, 0);
    const auto pasteAndCheck = [&] {
        const int end = static_cast<int>(editor.song().order.size());
        REQUIRE(editor.apply(pasteAsCopies(group, end)).ok());
        CHECK(editor.song().findPattern(firstRow(editor.song()).at(end))->slots == first.slots);
        CHECK(editor.song().findPattern(firstRow(editor.song()).at(end + 1))->slots == Pattern{}.slots);
    };

    // The empty 01 leaves the song, so the copy of 00 takes its number.
    REQUIRE(editor.apply(removeFromOrder(1)).ok());
    pasteAndCheck();
    CHECK(strip(editor) == "0 1 2");
    pasteAndCheck();
    CHECK(strip(editor) == "0 1 2 3 4");

    REQUIRE(editor.apply(clearSlots(0, SlotRect::wholeGrid())).ok());
    pasteAndCheck();
    REQUIRE(editor.apply(removePattern(numbered(0))).ok());
    pasteAndCheck();
}

TEST_CASE("a clone that takes a copied number does not end up in the copy")
{
    Editor editor = playing({0});
    REQUIRE(editor.apply(addPatternAfter({0, 0})).ok());
    const CopiedColumns group = copyPlaces(editor.song(), 1, 1);
    REQUIRE(editor.apply(removeFromOrder(1)).ok());
    REQUIRE(editor.apply(copyPattern({0, 0})).ok());
    CHECK(strip(editor) == "0 1");
    CHECK(isCopy(editor, 1, 0));

    REQUIRE(editor.apply(pasteAsCopies(group, 2)).ok());
    CHECK(strip(editor) == "0 1 2");
    CHECK(holdsNothing(editor, 2));

    // Repeating is about the number, so it plays what 01 holds now.
    REQUIRE(editor.apply(insertGroupInOrder(3, group.columns)).ok());
    CHECK(strip(editor) == "0 1 2 1");
}

TEST_CASE("only positions that exist can be copied")
{
    const Editor editor = playing({0, 1});
    CHECK(copyPlaces(editor.song(), 0, 2).columns == editor.song().order);
    CHECK(copyPlaces(editor.song(), 0, 2).patterns == std::vector{pattern(editor, 0), pattern(editor, 1)});
    CHECK(copyPlaces(editor.song(), 1, 1).columns == inFirstRow({numbered(1)}));
    CHECK(copyPlaces(editor.song(), 1, 1).patterns == std::vector{pattern(editor, 1)});
    CHECK(copyPlaces(editor.song(), -1, 1).isEmpty());
    CHECK(copyPlaces(editor.song(), 2, 1).isEmpty());
    CHECK(copyPlaces(editor.song(), 1, 2).isEmpty());
    CHECK(copyPlaces(editor.song(), 1, INT_MAX).isEmpty());
    CHECK(copyPlaces(editor.song(), 0, 0).isEmpty());
    CHECK(copyPlaces(editor.song(), 0, INT_MIN).isEmpty());
}

TEST_CASE("an empty group cannot be pasted")
{
    Editor editor;
    checkRefused(editor, insertGroupInOrder(0, {}));
    checkRefused(editor, pasteAsCopies({}, 0));
}

TEST_CASE("the song stops growing at 500 positions, and a group fits completely or not at all")
{
    Editor editor = playing(std::vector<int>(mostOrderEntries - 1, 0));
    checkRefused(editor, insertGroupInOrder(0, inFirstRow({numbered(0), numbered(0)})));
    checkRefused(editor, pasteAsCopies(copyPlaces(editor.song(), 0, 2), 0));
    for (const int place : {0, 1, mostOrderEntries - 1})
        CHECK(editor.check(copyPatternBetween({0, 0}, {place, 1}, CopyOfPattern::withNewNumber)).ok());
    REQUIRE(editor.apply(insertInOrder(0, Column::with(numbered(0)))).ok());
    editor = playing(std::vector<int>(mostOrderEntries, 0));
    checkRefused(editor, insertInOrder(0, Column::with(numbered(0))));
    checkRefused(editor, addColumn(0));
    checkRefused(editor, addPatternAfter({0, 0}));
    checkRefused(editor, copyPattern({0, 0}));
    checkRefused(editor, repeatPattern({0, 0}));
    CHECK(editor.check(addPatternIn({0, 1})).ok());
    for (const auto kind : {CopyOfPattern::withNewNumber, CopyOfPattern::withSameNumber}) {
        checkRefused(editor, copyPatternTo({0, 0}, {mostOrderEntries, 0}, kind));
        CHECK(editor.check(copyPatternTo({0, 0}, {0, 1}, kind)).ok());
        for (const int place : {0, 1, mostOrderEntries})
            CHECK(editor.check(copyPatternBetween({0, 0}, {place, 1}, kind)).error().message ==
                  "A song can have 500 columns at most.");
    }
}

/// This many patterns, three in each place.
std::string threePerPlace(int patterns)
{
    std::string places = "0";
    for (int number = 1; number < patterns; ++number)
        places += (number % 3 == 0 ? " " : "/") + std::to_string(number);
    return places;
}

TEST_CASE("when all 1,000 numbers are in use, only repeating still works")
{
    Editor editor = laidOut(threePerPlace(999));
    checkRefused(editor, pasteAsCopies(copyPlaces(editor.song(), 0, 1), 1));
    checkRefused(editor, addColumn(0));
    REQUIRE(editor.apply(addPatternIn({0, 3})).ok());

    Editor full{editor.song()};
    checkRefused(full, addPatternIn({1, 3}));
    checkRefused(full, copyPattern({0, 0}));
    checkRefused(full, copyPatternTo({0, 0}, {1, 3}, CopyOfPattern::withNewNumber));
    CHECK(full.check(copyPatternTo({0, 0}, {1, 3}, CopyOfPattern::withSameNumber)).ok());
    checkRefused(full, copyPatternBetween({0, 0}, {1, 3}, CopyOfPattern::withNewNumber));
    CHECK(full.check(copyPatternBetween({0, 0}, {1, 3}, CopyOfPattern::withSameNumber)).ok());
    CHECK(full.check(addPatternIn({1, 3})).error().message == "A song can have 1000 patterns at most.");
    CHECK(full.apply(setInOrder({1, 3}, numbered(999))).ok());
}

TEST_CASE("in a full song, an empty pattern that does not play makes room")
{
    Editor editor = laidOut(threePerPlace(1000));
    REQUIRE(editor.apply(removeFromColumn({17, 0})).ok());
    CHECK_FALSE(editor.check(copyPattern({16, 0})).ok()); // 51 still holds a note.
    REQUIRE(editor.apply(setInOrder({17, 0}, numbered(51))).ok());
    REQUIRE(editor.apply(clearSlots(17, SlotRect::wholeTrack(0))).ok());
    REQUIRE(editor.apply(removeFromColumn({17, 0})).ok());
    REQUIRE(editor.apply(copyPattern({16, 0})).ok());
    CHECK(editor.song().order.at(17).at(0) == numbered(51));
    CHECK(isCopy(editor, 51, 48));
    CHECK(editor.song().patterns.size() == 1000);
    CHECK_FALSE(editor.check(addPatternIn({0, 3})).ok());
}

TEST_CASE("places and patterns that do not exist are refused")
{
    Editor editor = playing({0, 1});
    const PatternId gone = numbered(77);
    for (const int place : {-1, 3, INT_MAX, INT_MIN}) {
        checkRefused(editor, addColumn(place));
        checkRefused(editor, insertInOrder(place, Column::with(numbered(0))));
        checkRefused(editor, insertGroupInOrder(place, inFirstRow({numbered(0)})));
        checkRefused(editor, pasteAsCopies(copyAll(editor), place));
    }
    for (const int count : {-1, 0, 3, INT_MAX, INT_MIN})
        checkRefused(editor, removeFromOrder(0, count));
    for (const int place : {-1, 2, INT_MAX, INT_MIN}) {
        checkRefused(editor, removeFromOrder(place));
        checkRefused(editor, copyColumn(place));
        for (const OrderSlot slot : {OrderSlot{place, 0}, OrderSlot{0, place == 2 ? rowCount : place}}) {
            checkRefused(editor, addPatternAfter(slot));
            checkRefused(editor, addPatternIn(slot));
            checkRefused(editor, copyPattern(slot));
            checkRefused(editor, repeatPattern(slot));
            checkRefused(editor, removeFromColumn(slot));
            checkRefused(editor, movePattern(slot, {0, 0}));
            for (const auto kind : {CopyOfPattern::withNewNumber, CopyOfPattern::withSameNumber}) {
                checkRefused(editor, copyPatternTo(slot, {0, 0}, kind));
                checkRefused(editor, copyPatternBetween(slot, {0, 0}, kind));
            }
            checkRefused(editor, setInOrder(slot, numbered(0)));
        }
        checkRefused(editor, moveInOrder(place, 0));
        checkRefused(editor, moveInOrder(0, place));
    }
    checkRefused(editor, removePattern(gone));
    for (const OrderSlot nowhere : {OrderSlot{-1, 0}, {3, 0}, {0, -1}, {0, rowCount}, {INT_MAX, 0}, {INT_MIN, 0}})
        checkRefused(editor, movePattern({0, 0}, nowhere));
    for (const OrderSlot nowhere : {OrderSlot{-1, 0}, {3, 0}, {0, -1}, {0, rowCount}, {2, rowCount}, {INT_MAX, 0}}) {
        checkRefused(editor, copyPatternTo({0, 0}, nowhere, CopyOfPattern::withNewNumber));
        checkRefused(editor, copyPatternBetween({0, 0}, nowhere, CopyOfPattern::withNewNumber));
    }
    checkRefused(editor, insertInOrder(0, Column::with(gone)));
    checkRefused(editor, insertGroupInOrder(0, inFirstRow({numbered(0), gone})));
}

TEST_CASE("asking whether a change is allowed changes nothing")
{
    Editor editor = playing({0});
    int changes = 0;
    editor.onChange = [&] { ++changes; };
    const auto before = editor.snapshot();
    CHECK(editor.check(addColumn(1)).ok());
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
    CHECK(editor.song().tracks.at(6).volume == TrackSettings{}.volume);
    CHECK(editor.song().masterVolume == Volume{100});
    REQUIRE(editor.apply(setMasterVolume(Volume{35})).ok());
    CHECK(editor.song().masterVolume == Volume{35});
    CHECK(editor.song().tracks.at(7).volume == Volume{0});
    CHECK_FALSE(editor.check(setTrackVolume(-1, Volume{50})).ok());
    CHECK_FALSE(editor.check(setTrackVolume(trackCount, Volume{50})).ok());
}

TEST_CASE("mute and solo are set for each track by itself, and each is one undo step")
{
    Editor editor;
    const Song before = editor.song();
    REQUIRE(editor.apply(setMuted(2, true)).ok());
    REQUIRE(editor.apply(setSolo(2, true)).ok());
    REQUIRE(editor.apply(setSolo(7, true)).ok());
    for (int track = 0; track < trackCount; ++track) {
        CAPTURE(track);
        CHECK(editor.song().tracks.at(track).mute == (track == 2));
        CHECK(editor.song().tracks.at(track).solo == (track == 2 || track == 7));
        CHECK(editor.song().tracks.at(track).volume == before.tracks.at(track).volume);
    }
    REQUIRE(editor.apply(setSolo(2, false)).ok());
    CHECK_FALSE(editor.song().tracks.at(2).solo);
    CHECK(editor.song().tracks.at(2).mute);
    CHECK(editor.undo()->label == "Solo off");
    CHECK(editor.undo()->label == "Solo");
    CHECK(editor.undo()->label == "Solo");
    CHECK(editor.undo()->label == "Mute");
    CHECK(editor.song() == before);

    REQUIRE(editor.apply(setMuted(0, false)).ok());
    CHECK_FALSE(editor.canUndo()); // It was not muted, so nothing changed.
    for (const int noTrack : {-1, trackCount}) {
        CHECK_FALSE(editor.check(setMuted(noTrack, true)).ok());
        CHECK_FALSE(editor.check(setSolo(noTrack, true)).ok());
    }
}

TEST_CASE("volume, mute and solo of four tracks leave those of each track alone, and one drag is one undo step")
{
    Editor editor;
    const Song before = editor.song();
    CHECK(before.trackGroups == std::array<TrackGroupSettings, rowCount>{});
    CHECK(before.trackGroups[0].volume == Volume{100});
    editor.beginGroup();
    for (int percent = 99; percent >= 40; --percent)
        REQUIRE(editor.apply(setTrackGroupVolume(1, Volume{percent})).ok());
    editor.endGroup();
    REQUIRE(editor.apply(setTrackGroupMuted(1, true)).ok());
    REQUIRE(editor.apply(setTrackGroupSolo(3, true)).ok());
    CHECK(editor.song().tracks == before.tracks);
    CHECK(editor.song().trackGroups
        == std::array<TrackGroupSettings, rowCount>{{{}, {.volume = Volume{40}, .mute = true}, {}, {.solo = true}}});

    CHECK(editor.undo()->label == "Solo");
    CHECK(editor.undo()->label == "Mute");
    CHECK(editor.song().trackGroups[1].volume == Volume{40});
    CHECK(editor.undo()->label == "Volume of four tracks");
    CHECK(editor.song() == before);
    CHECK_FALSE(editor.canUndo());
    editor.redo();
    CHECK(editor.song().trackGroups[1].volume == Volume{40});

    for (const int noRow : {-1, rowCount}) {
        CHECK_FALSE(editor.check(setTrackGroupVolume(noRow, Volume{50})).ok());
        CHECK_FALSE(editor.check(setTrackGroupMuted(noRow, true)).ok());
        CHECK_FALSE(editor.check(setTrackGroupSolo(noRow, true)).ok());
    }
}

TEST_CASE("a new song has a delay in FX 1 that no track sends to")
{
    const Song song = makeNewSong();
    CHECK(song.effects[0] == Effect{Delay{}});
    CHECK(std::all_of(song.effects.begin() + 1, song.effects.end(),
        [](const Effect& effect) { return effect == Effect{NoEffect{}}; }));
    CHECK(std::ranges::all_of(song.tracks, [](const TrackSettings& track) { return track.sends == noSends; }));
}

TEST_CASE("each send and each effect is set by itself, and each is one undo step")
{
    Editor editor;
    const Song before = editor.song();
    const Delay slow{.left = EchoSteps{8}, .right = EchoSteps{6}, .repeats = Repeats{55}};
    REQUIRE(editor.apply(setSend(2, 7, Volume{40})).ok());
    REQUIRE(editor.apply(setEffect(7, slow)).ok());
    for (int track = 0; track < trackCount; ++track)
        for (int place = 0; place < effectPlaceCount; ++place) {
            CAPTURE(track);
            CAPTURE(place);
            CHECK(editor.song().tracks.at(track).sends.at(place) == Volume{track == 2 && place == 7 ? 40 : 0});
        }
    CHECK(editor.song().effects.at(0) == before.effects.at(0));
    CHECK(editor.song().effects.at(7) == Effect{slow});
    CHECK(editor.undo()->label == "Effect");
    CHECK(editor.undo()->label == "Send");
    CHECK(editor.song() == before);

    for (const int noTrack : {-1, trackCount})
        CHECK_FALSE(editor.check(setSend(noTrack, 0, Volume{1})).ok());
    for (const int noPlace : {-1, effectPlaceCount}) {
        CHECK_FALSE(editor.check(setSend(0, noPlace, Volume{1})).ok());
        CHECK_FALSE(editor.check(setEffect(noPlace, NoEffect{})).ok());
    }
}

TEST_CASE("a preset gives an effect its settings, leaves On as it is, and the song knows which one it was until Undo")
{
    Editor editor;
    const Delay slow{.left = EchoSteps{8}, .repeats = Repeats{60}}, fast{.left = EchoSteps{1}, .repeats = Repeats{20}};
    const Identity slowPreset, fastPreset;
    const auto chosen = [&](int place) { return editor.song().effectPresets.value.at(place); };
    CHECK(chosen(0) == std::nullopt);

    REQUIRE(editor.apply(chooseEffectPreset(0, slow, slowPreset)).ok());
    CHECK(editor.song().effects[0] == Effect{slow});
    CHECK(chosen(0) == slowPreset);
    CHECK(chosen(1) == std::nullopt);
    REQUIRE(editor.apply(switchEffect(0, false)).ok());
    REQUIRE(editor.apply(chooseEffectPreset(0, fast, fastPreset)).ok());
    Delay fastButOff = fast;
    fastButOff.isOn = false;
    CHECK(editor.song().effects[0] == Effect{fastButOff});
    CHECK(chosen(0) == fastPreset);

    CHECK(editor.undo()->label == "Preset");
    CHECK(chosen(0) == slowPreset);
    editor.undo();
    editor.undo();
    CHECK(chosen(0) == std::nullopt);
    CHECK(editor.song().effects[0] == Effect{Delay{}});
}

TEST_CASE("a preset brings its Mix, Bass cut and Auto Gain, and the compressor goes on listening to the same track, until Undo")
{
    Editor editor;
    const Compressor before{
        .sidechain = CompressorSidechain{5}, .bassCut = CompressorBassCut{80}, .autoGain = false, .isOn = false};
    const Compressor ofPreset{.threshold = CompressorThreshold{-20},
        .mix = CompressorMix{40},
        .bassCut = CompressorBassCut{150},
        .autoGain = true};
    for (const int place : {2, firstPlaceOf(Rack::master), firstPlaceOf(Rack::group3) + 1}) {
        CAPTURE(place);
        REQUIRE(editor.apply(setEffectAt(place, before)).ok());
        REQUIRE(editor.apply(chooseEffectPreset(place, ofPreset, Identity{})).ok());
        Compressor expected = ofPreset;
        expected.sidechain = before.sidechain;
        expected.isOn = false;
        CHECK(effectAt(editor.song(), place) == Effect{expected});
        editor.undo();
        CHECK(effectAt(editor.song(), place) == Effect{before});
    }
}

TEST_CASE("a preset brings Clean bass and Mode to a tube drive while keeping Mix and On, until Undo")
{
    Editor editor;
    const TubeDrive before{.drive = TubeDriveAmount{30},
        .isOn = false,
        .mix = EffectMix{55},
        .cleanBass = TubeDriveBass{90},
        .mode = TubeDrive::Mode::tube};
    const TubeDrive ofPreset{.drive = TubeDriveAmount{75},
        .tone = TubeDriveTone{60},
        .cleanBass = TubeDriveBass{150},
        .mode = TubeDrive::Mode::tape};
    for (const int place : {2, firstPlaceOf(Rack::master), firstPlaceOf(Rack::group3) + 1}) {
        CAPTURE(place);
        REQUIRE(editor.apply(setEffectAt(place, before)).ok());
        REQUIRE(editor.apply(chooseEffectPreset(place, ofPreset, Identity{})).ok());
        TubeDrive expected = ofPreset;
        expected.mix = before.mix;
        expected.isOn = false;
        CHECK(effectAt(editor.song(), place) == Effect{expected});
        editor.undo();
        CHECK(effectAt(editor.song(), place) == Effect{before});
    }
}

TEST_CASE("a preset brings Box and Mic to an amp while keeping Mix and On, with Undo and Redo")
{
    Editor editor;
    const Amp before{.gain = AmpGain{40},
        .model = Amp::Model::britishCrunch,
        .isOn = false,
        .mix = EffectMix{65},
        .box = Amp::Box::smallBox,
        .mic = Amp::Mic::nearRim};
    const Amp ofPreset{.gain = AmpGain{75},
        .model = Amp::Model::metal,
        .box = Amp::Box::wall,
        .mic = Amp::Mic::farRim};
    for (const int place : {2, firstPlaceOf(Rack::master), firstPlaceOf(Rack::group3) + 1}) {
        CAPTURE(place);
        REQUIRE(editor.apply(setEffectAt(place, before)).ok());
        REQUIRE(editor.apply(chooseEffectPreset(place, ofPreset, Identity{})).ok());
        Amp expected = ofPreset;
        expected.mix = before.mix;
        expected.isOn = false;
        CHECK(effectAt(editor.song(), place) == Effect{expected});
        editor.undo();
        CHECK(effectAt(editor.song(), place) == Effect{before});
        editor.redo();
        CHECK(effectAt(editor.song(), place) == Effect{expected});
    }
}

TEST_CASE("a preset brings Octave and Starve to a fuzz while keeping Mix and On, until Undo and Redo")
{
    Editor editor;
    const Fuzz before{.drive = FuzzDrive{45},
        .fuzz = FuzzAmount{20},
        .isOn = false,
        .mix = EffectMix{60},
        .octave = FuzzOctave{15},
        .starve = FuzzStarve{25}};
    const Fuzz ofPreset{.drive = FuzzDrive{80},
        .fuzz = FuzzAmount{50},
        .tone = FuzzTone{70},
        .octave = FuzzOctave{80},
        .starve = FuzzStarve{75}};
    for (const int place : {2, firstPlaceOf(Rack::master), firstPlaceOf(Rack::group2) + 1}) {
        CAPTURE(place);
        REQUIRE(editor.apply(setEffectAt(place, before)).ok());
        REQUIRE(editor.apply(chooseEffectPreset(place, ofPreset, Identity{})).ok());
        Fuzz expected = ofPreset;
        expected.mix = before.mix;
        expected.isOn = false;
        CHECK(effectAt(editor.song(), place) == Effect{expected});
        REQUIRE(editor.undo());
        CHECK(effectAt(editor.song(), place) == Effect{before});
        REQUIRE(editor.redo());
        CHECK(effectAt(editor.song(), place) == Effect{expected});
    }
}

TEST_CASE("a filter goes on listening to the same track with another preset")
{
    Editor editor;
    REQUIRE(editor.apply(setEffectAt(2, TrackFilter{.follow = Follow{20}, .sidechain = Sidechain{5}})).ok());
    REQUIRE(editor.apply(chooseEffectPreset(2, TrackFilter{.follow = Follow{90}}, Identity{})).ok());
    CHECK(editor.song().effects[2] == Effect{TrackFilter{.follow = Follow{90}, .sidechain = Sidechain{5}}});
}

TEST_CASE("tremolo step rhythm settings support Undo, Redo, and presets while keeping On and Mix")
{
    Editor editor;
    const Tremolo before{.depth = TremoloDepth{80}, .isOn = false, .mix = EffectMix{45}};
    Tremolo stepped = before;
    stepped.useSteps = true;
    stepped.patternLength = TremoloPatternLength::of12;
    stepped.stepLevels[0] = TremoloStepLevel{15};
    stepped.stepLevels[11] = TremoloStepLevel{95};

    for (const int place : {2, firstPlaceOf(Rack::master), firstPlaceOf(Rack::group2) + 1}) {
        CAPTURE(place);
        REQUIRE(editor.apply(setEffectAt(place, before)).ok());
        REQUIRE(editor.apply(setEffectAt(place, stepped)).ok());
        CHECK(effectAt(editor.song(), place) == Effect{stepped});

        REQUIRE(editor.undo().has_value());
        CHECK(effectAt(editor.song(), place) == Effect{before});
        REQUIRE(editor.redo().has_value());
        CHECK(effectAt(editor.song(), place) == Effect{stepped});

        Tremolo ofPreset{};
        ofPreset.useSteps = true;
        ofPreset.patternLength = TremoloPatternLength::of8;
        ofPreset.stepLevels[3] = TremoloStepLevel{20};
        REQUIRE(editor.apply(chooseEffectPreset(place, ofPreset, Identity{})).ok());
        Tremolo expected = ofPreset;
        expected.isOn = false;
        expected.mix = before.mix;
        CHECK(effectAt(editor.song(), place) == Effect{expected});

        REQUIRE(editor.undo().has_value());
        CHECK(effectAt(editor.song(), place) == Effect{stepped});
    }
}

TEST_CASE("a pumper or a gate goes on listening to the same track with another preset, until Undo")
{
    const auto check = [](const Effect& before, const Effect& ofPreset, const Effect& expected) {
        Editor editor;
        REQUIRE(editor.apply(setEffectAt(2, before)).ok());
        REQUIRE(editor.apply(chooseEffectPreset(2, ofPreset, Identity{})).ok());
        CHECK(editor.song().effects[2] == expected);
        editor.undo();
        CHECK(editor.song().effects[2] == before);
    };
    constexpr Sidechain kick{5};
    check(Pumper{.sidechain = kick}, Pumper{.depth = PumperDepth{90}},
        Pumper{.depth = PumperDepth{90}, .sidechain = kick});
    check(Gate{.sidechain = kick}, Gate{.range = GateRange{12}}, Gate{.range = GateRange{12}, .sidechain = kick});
}

TEST_CASE("the same settings from another preset are a step of their own")
{
    Editor editor;
    const Identity one, other;
    REQUIRE(editor.apply(chooseEffectPreset(0, Delay{}, one)).ok());
    REQUIRE(editor.apply(chooseEffectPreset(0, Delay{}, other)).ok());
    CHECK(editor.song().effectPresets.value[0] == other);
    editor.undo();
    CHECK(editor.song().effectPresets.value[0] == one);
}

TEST_CASE("settings that change keep the chosen preset, and another kind of effect in its place does not")
{
    Editor editor;
    const Identity preset;
    REQUIRE(editor.apply(chooseEffectPreset(0, Delay{}, preset)).ok());
    REQUIRE(editor.apply(setEffect(0, Delay{.repeats = Repeats{70}})).ok());
    CHECK(editor.song().effectPresets.value[0] == preset);
    REQUIRE(editor.apply(setEffect(0, Reverb{})).ok());
    CHECK(editor.song().effectPresets.value[0] == std::nullopt);
    editor.undo();
    CHECK(editor.song().effectPresets.value[0] == preset);
}

TEST_CASE("the places of Master have presets of their own, counted behind those of the rack")
{
    Editor editor;
    const Identity ofRack, ofMaster;
    const Delay slow{.left = EchoSteps{8}};
    REQUIRE(editor.apply(setMasterEffect(1, Delay{.isOn = false})).ok());
    REQUIRE(editor.apply(setEffect(1, Delay{})).ok());
    REQUIRE(editor.apply(chooseEffectPreset(1, Delay{}, ofRack)).ok());
    REQUIRE(editor.apply(chooseEffectPreset(effectPlaceCount + 1, slow, ofMaster)).ok());
    Delay slowButOff = slow;
    slowButOff.isOn = false;
    CHECK(editor.song().masterEffects[1] == Effect{slowButOff});
    CHECK(editor.song().effects[1] == Effect{Delay{}});
    CHECK(editor.song().effectPresets.value[1] == ofRack);
    CHECK(editor.song().effectPresets.value[effectPlaceCount + 1] == ofMaster);

    REQUIRE(editor.apply(setMasterEffect(1, Reverb{})).ok());
    CHECK(editor.song().effectPresets.value[1] == ofRack);
    CHECK(editor.song().effectPresets.value[effectPlaceCount + 1] == std::nullopt);
}

TEST_CASE("a preset for another kind of effect, for an empty place or for no place is refused")
{
    Editor editor;
    CHECK_FALSE(editor.check(chooseEffectPreset(0, Reverb{}, Identity{})).ok());
    CHECK_FALSE(editor.check(chooseEffectPreset(1, Delay{}, Identity{})).ok());
    CHECK_FALSE(editor.check(chooseEffectPreset(1, NoEffect{}, Identity{})).ok());
    CHECK_FALSE(editor.check(chooseEffectPreset(effectPlaceCount + 1, Delay{}, Identity{})).ok()); // Of Master.
    for (const int noPlace : {-1, allEffectPlaceCount})
        CHECK_FALSE(editor.check(chooseEffectPreset(noPlace, Delay{}, Identity{})).ok());
}

TEST_CASE("an effect that is switched off keeps its settings, and an empty place has nothing to switch")
{
    Editor editor;
    const Delay slow{.left = EchoSteps{8}, .repeats = Repeats{60}};
    REQUIRE(editor.apply(setEffect(2, slow)).ok());
    REQUIRE(editor.apply(switchEffect(2, false)).ok());
    Delay off = slow;
    off.isOn = false;
    CHECK(editor.song().effects[2] == Effect{off});
    CHECK(editor.song().effects[0] == Effect{Delay{}});
    CHECK(editor.undo()->label == "Effect off");
    CHECK(editor.song().effects[2] == Effect{slow});

    CHECK_FALSE(editor.check(switchEffect(1, true)).ok());
    for (const int noPlace : {-1, effectPlaceCount})
        CHECK_FALSE(editor.check(switchEffect(noPlace, true)).ok());
}

TEST_CASE("a new song has an EQ on the first place of Master, which is on and flat, and nothing to undo or to save")
{
    const Editor editor;
    CHECK(editor.song().masterEffects == MasterPlaces{Eq{}, NoEffect{}, NoEffect{}, NoEffect{}});
    CHECK(Eq{}.isOn);
    for (const EqBand& band : Eq{}.bands) {
        CHECK(band.gain == EqGain{0});
        CHECK(hasGain(band.type)); // At 0 dB, it changes nothing then.
    }
    CHECK_FALSE(editor.canUndo());
    CHECK_FALSE(editor.hasUnsavedChanges());
    CHECK(Song{}.masterEffects == MasterPlaces{}); // As in the file of a song that says nothing about Master.
}

TEST_CASE("each effect on Master is set and switched by itself, and Undo brings back the one before")
{
    Editor editor;
    const Song before = editor.song();
    const Compressor strong{.threshold = CompressorThreshold{-30}};
    REQUIRE(editor.apply(setMasterEffect(3, strong)).ok());
    CHECK(editor.song().masterEffects == MasterPlaces{Eq{}, NoEffect{}, NoEffect{}, strong});
    CHECK(editor.song().effects == before.effects);

    Compressor off = strong;
    off.isOn = false;
    REQUIRE(editor.apply(switchMasterEffect(3, false)).ok());
    CHECK(editor.song().masterEffects[3] == Effect{off});
    CHECK(editor.undo()->label == "Effect off");
    CHECK(editor.song().masterEffects[3] == Effect{strong});
    CHECK(editor.undo()->label == "Effect");
    CHECK(editor.song() == before);

    REQUIRE(editor.apply(setMasterEffect(0, Maximizer{})).ok());
    CHECK(editor.song().masterEffects[0] == Effect{Maximizer{}});
    CHECK_FALSE(editor.apply(setEffect(0, Maximizer{})).ok()); // It looks ahead, so it is only for Master.
    CHECK(editor.song().effects == before.effects);
    CHECK(editor.undo()->label == "Effect");

    CHECK_FALSE(editor.check(switchMasterEffect(1, true)).ok()); // The place is empty.
    for (const int noPlace : {-1, masterPlaceCount}) {
        CHECK_FALSE(editor.check(setMasterEffect(noPlace, NoEffect{})).ok());
        CHECK_FALSE(editor.check(switchMasterEffect(noPlace, true)).ok());
    }
}

TEST_CASE("one command sets the effect in a place of any rack, and one switches it")
{
    const auto afterBoth = [](const Command& put, const Command& turnOff) {
        Editor editor;
        REQUIRE(editor.apply(put).ok());
        REQUIRE(editor.apply(turnOff).ok());
        return editor.song();
    };
    for (int place = 0; place < effectPlaceCount; ++place)
        CHECK(afterBoth(setEffectAt(place, Eq{}), switchEffectAt(place, false))
              == afterBoth(setEffect(place, Eq{}), switchEffect(place, false)));
    for (int place = 0; place < masterPlaceCount; ++place)
        CHECK(afterBoth(setEffectAt(effectPlaceCount + place, Eq{}), switchEffectAt(effectPlaceCount + place, false))
              == afterBoth(setMasterEffect(place, Eq{}), switchMasterEffect(place, false)));

    const Editor editor;
    for (int place = 0; place < allEffectPlaceCount; ++place) {
        CAPTURE(place);
        CHECK(editor.check(setEffectAt(place, Maximizer{})).ok() == (place >= effectPlaceCount));
    }
    for (const int noPlace : {-1, allEffectPlaceCount}) {
        CHECK_FALSE(editor.check(setEffectAt(noPlace, NoEffect{})).ok());
        CHECK_FALSE(editor.check(switchEffectAt(noPlace, true)).ok());
    }
}

TEST_CASE("pumper custom curve edits support Undo, Redo, presets, and reject invalid curves")
{
    Editor editor;
    const Pumper initial{.depth = PumperDepth{85}, .sidechain = Sidechain{2}, .isOn = false, .mix = EffectMix{60}};
    const PumperCurve curve = doublePumperCurve();
    for (const int place : {3, firstPlaceOf(Rack::master), firstPlaceOf(Rack::group3) + 2}) {
        CAPTURE(place);
        REQUIRE(editor.apply(setEffectAt(place, initial)).ok());
        REQUIRE(editor.apply(setPumperCurve(place, curve)).ok());
        Pumper withCurve = initial;
        withCurve.customCurve = curve;
        CHECK(effectAt(editor.song(), place) == Effect{withCurve});

        REQUIRE(editor.undo().has_value());
        CHECK(effectAt(editor.song(), place) == Effect{initial});
        REQUIRE(editor.redo().has_value());
        CHECK(effectAt(editor.song(), place) == Effect{withCurve});

        REQUIRE(editor.apply(setPumperCurve(place, std::nullopt)).ok());
        CHECK(effectAt(editor.song(), place) == Effect{initial});

        Pumper ofPreset{};
        ofPreset.customCurve = smoothPumperCurve();
        REQUIRE(editor.apply(chooseEffectPreset(place, ofPreset, Identity{})).ok());
        Pumper expected = ofPreset;
        expected.isOn = false;
        expected.sidechain = initial.sidechain;
        expected.mix = initial.mix;
        CHECK(effectAt(editor.song(), place) == Effect{expected});
        REQUIRE(editor.undo().has_value());
        CHECK(effectAt(editor.song(), place) == Effect{initial});
    }

    CHECK_FALSE(editor.apply(setPumperCurve(0, curve)).ok()); // FX 1 holds a Delay.
    CHECK_FALSE(editor.apply(setPumperCurve(-1, curve)).ok());
    PumperCurve broken{};
    broken.count = 1;
    CHECK_FALSE(editor.apply(setPumperCurve(3, broken)).ok());
}

TEST_CASE("copying a stutter between songs leaves each editor with its own undo")
{
    Editor a;
    Editor b;
    const Stutter fill{.length = StutterLength{0}, .every = StutterEvery{6}, .chop = true};
    REQUIRE(a.apply(setEffect(0, fill)).ok());
    const auto before = b.song().masterEffects[0];
    REQUIRE(b.apply(setMasterEffect(0, a.song().effects[0])).ok());
    REQUIRE(a.undo());
    CHECK(b.song().masterEffects[0] == Effect{fill});
    REQUIRE(b.undo());
    CHECK(b.song().masterEffects[0] == before);
}
