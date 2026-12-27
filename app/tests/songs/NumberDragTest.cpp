// Drags with the middle and the right button on the numbers above the columns.

#include "../Messages.h"
#include "SongRig.h"

#include "core/edit/SongCommands.h"

#include <array>
#include <map>
#include <set>

using namespace iconsequence;
using test::ColumnNumbers;
using test::SongRig;
using Columns = std::vector<ColumnNumbers>;
using Mods = juce::ModifierKeys;
using Span = songs::NumberFace::Span;

namespace {
constexpr int left = Mods::leftButtonModifier, middle = Mods::middleButtonModifier, right = Mods::rightButtonModifier;
constexpr float width = songs::ColumnBox::width;
constexpr int none = -1;
const Columns fourColumns{{0, 1}, {2, none, 3}, {0, 4}, {5}};

std::string textOf(const Columns& columns)
{
    return test::orderAsText(test::songWithColumns(columns));
}

struct NumberRig : SongRig {
    explicit NumberRig(const Columns& columns = fourColumns) : SongRig(columns) { app.workspace.addListener(&ear); }
    ~NumberRig() { app.workspace.removeListener(&ear); }

    // Where the column at this place begins, on its number. Behind the last one is the end of the song.
    juce::Point<float> border(int place)
    {
        return middleOf(0).translated(width * (static_cast<float>(place) - 0.5f), 0);
    }

    void press(int keysAndButtons, juce::Point<float> point)
    {
        mouse.held = Mods{keysAndButtons};
        mouse.press(point);
    }
    void letGo()
    {
        mouse.release();
        mouse.held = Mods{left};
        deliverChanges();
    }
    // First a little way to the side that decides what the right button does, and then to the end.
    void drag(int button, int from, juce::Point<float> to, float firstTo = 5)
    {
        press(button, middleOf(from));
        mouse.dragTo(middleOf(from).translated(firstTo, 0));
        mouse.dragTo(to);
        letGo();
    }

    template <typename Kind>
    Kind* onTop()
    {
        for (auto* child : strip.getChildren())
            for (auto* columns : child->getChildren())
                for (auto* holder : columns->getChildren())
                    for (auto* box : holder->getChildren())
                        if (auto* found = dynamic_cast<Kind*>(box); found && found->isAlwaysOnTop())
                            return found->isVisible() ? found : nullptr;
        return nullptr;
    }
    // The place where the line is, if whole columns would come in there.
    std::optional<int> line()
    {
        const auto* mark = onTop<songs::DropMark>();
        return mark && mark->isForColumns() ? std::optional(mark->target().slot.place) : std::nullopt;
    }
    std::string groupInView()
    {
        std::string text;
        for (int place = 0; auto* box = columnInView(place); ++place)
            if (box->number.face().span != Span::none)
                text += (text.empty() ? "" : " ") + std::to_string(place + 1);
        return text;
    }
    Pattern patternAt(OrderSlot slot) const
    {
        const Song& song = app.editor.song();
        return *song.findPattern(*song.order.at(static_cast<std::size_t>(slot.place)).at(slot.row));
    }
    juce::String deleteSays() { return test::find(area, "Delete").getButtonText(); }

    struct Said final : Workspace::Listener {
        void messageToShow(const juce::String& text) override { last = text; }
        juce::String last;
    };
    Said ear;
};

struct Kind {
    const char* name;
    int button;
    CopyOfPattern copies;
};
constexpr Kind clone{"clone", middle, CopyOfPattern::withNewNumber};
constexpr Kind repeat{"repeat", right, CopyOfPattern::withSameNumber};

// The song after copies of these columns came in at this place. A clone gets the lowest numbers that are free, from the
// lowest number of a pattern on.
Columns withCopies(Columns columns, PlaceRange from, int place, CopyOfPattern kind)
{
    Columns copies(columns.begin() + from.first, columns.begin() + from.last + 1);
    if (kind == CopyOfPattern::withNewNumber) {
        std::set<int> all, toCopy;
        for (const auto& column : columns)
            all.insert(column.begin(), column.end());
        for (const auto& column : copies)
            toCopy.insert(column.begin(), column.end());
        toCopy.erase(none);
        std::map<int, int> newNumbers{{none, none}};
        for (int next = 0; const int number : toCopy) {
            while (all.contains(next))
                ++next;
            newNumbers[number] = next;
            all.insert(next);
        }
        for (auto& column : copies)
            for (auto& number : column)
                number = newNumbers.at(number);
    }
    columns.insert(columns.begin() + place, copies.begin(), copies.end());
    return columns;
}
} // namespace

TEST_CASE("the middle button clones a column by its number and the right one repeats it, wherever two columns meet")
{
    for (const auto& kind : {clone, repeat})
        for (int from = 0; from < std::ssize(fourColumns); ++from)
            for (int place = 0; place <= std::ssize(fourColumns); ++place)
                for (const bool plays : {false, true}) {
                    CAPTURE(kind.name);
                    CAPTURE(from);
                    CAPTURE(place);
                    CAPTURE(plays);
                    NumberRig rig;
                    rig.tap(1);
                    if (plays) {
                        rig.app.workspace.togglePlay();
                        rig.runSteps(5);
                    }
                    const auto before = rig.app.editor.snapshot();
                    const auto heardBefore = rig.app.workspace.playhead();
                    const auto columnHeard = identityAt(before->order, heardBefore.place);

                    rig.drag(kind.button, from, rig.border(place).translated(1, 40)); // The height makes no difference.
                    const auto expected = withCopies(fourColumns, {from, from}, place, kind.copies);
                    CHECK(rig.order() == textOf(expected));
                    CHECK(rig.boxesInView() == rig.order());
                    CHECK(rig.selected() == std::to_string(place + 1)); // The new column, as after a Paste
                    CHECK(rig.selectedInView() == rig.selected());
                    CHECK_FALSE(rig.line());

                    if (plays) { // The music goes on where it was.
                        rig.runSteps(1);
                        const auto heardNow = rig.app.workspace.playhead();
                        CHECK(heardNow.step == heardBefore.step + 1);
                        CHECK(identityAt(rig.app.editor.song().order, heardNow.place) == columnHeard);
                    }
                    const auto after = rig.app.editor.snapshot();
                    rig.undo();
                    CHECK(rig.app.editor.song() == *before);
                    CHECK(haveSameIdentities(rig.app.editor.song(), *before));
                    CHECK_FALSE(rig.app.editor.canUndo());
                    rig.redo();
                    CHECK(rig.app.editor.song() == *after);
                }
}

TEST_CASE("while a column is copied by its number, a line shows where it comes in, and all others stand still")
{
    for (const auto& kind : {clone, repeat}) {
        CAPTURE(kind.name);
        NumberRig rig;
        rig.tap(2);
        rig.press(kind.button, rig.middleOf(1));
        for (float x = 0; x < 6 * width; x += 3) {
            CAPTURE(x);
            const auto start = rig.middleOf(1), pointer = start.withX(rig.border(0).x + x);
            if (x == 0)
                rig.mouse.dragTo(start.translated(5, 0)); // To the right first
            rig.mouse.dragTo(pointer);

            const bool isAtStart = std::abs(pointer.x - start.x) < 9;
            const int nearest = std::min(juce::roundToInt(x / width), 4);
            CHECK(rig.line() == (isAtStart ? std::nullopt : std::optional(nearest)));
            CHECK(rig.boxesInView() == textOf(fourColumns));
            CHECK(rig.selectedInView() == "3");

            const auto* lifted = rig.onTop<songs::ColumnBox>();
            REQUIRE(lifted);
            CHECK(lifted->number.face().place == (isAtStart ? 1 : nearest)); // The number that it will have
            CHECK(lifted->slots[0].face().number == 2);
            CHECK(lifted->slots[2].face().number == 3);
            CHECK_FALSE(lifted->slots[1].face().number);
            CHECK(rig.strip.getComponentAt(pointer)->getMouseCursor() == juce::MouseCursor::CopyingCursor);
        }
        rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
        CHECK_FALSE(rig.onTop<songs::ColumnBox>());
        CHECK_FALSE(rig.line());
        rig.letGo();
        CHECK(rig.order() == textOf(fourColumns));
        CHECK(rig.selected() == "3");
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("a clone hangs on the pointer in red and a repeat in green, a moved column in white, and so is the line")
{
    const auto edgeOf = [](juce::Component& box, int y) {
        const auto picture = box.createComponentSnapshot(box.getLocalBounds(), true, 1.0f);
        std::set<juce::uint32> colours;
        for (int x = 0; x < picture.getWidth(); ++x)
            colours.insert(picture.getPixelAt(x, y).getARGB());
        return colours;
    };
    struct Way {
        int button;
        juce::Colour colour;
        bool hasLine;
    };
    for (const auto& way : {Way{middle, look::colour::ribbitRed, true}, Way{right, look::colour::active, true},
                            Way{left, look::colour::focus, false}}) {
        CAPTURE(way.button);
        NumberRig rig;
        rig.press(way.button, rig.middleOf(1));
        rig.mouse.dragTo(rig.middleOf(1).translated(5, 0));
        rig.mouse.dragTo(rig.border(4));
        auto* lifted = rig.onTop<songs::ColumnBox>();
        REQUIRE(lifted);
        const int belowTheNumber = songs::NumberBox::height + 5; // Only the frame is that far out.
        for (const auto colour : {look::colour::ribbitRed, look::colour::active, look::colour::focus})
            CHECK(edgeOf(*lifted, belowTheNumber).contains(colour.getARGB()) == (colour == way.colour));
        auto* mark = rig.onTop<songs::DropMark>();
        CHECK((mark != nullptr) == way.hasLine);
        if (mark)
            CHECK(edgeOf(*mark, belowTheNumber).contains(way.colour.getARGB()));
        rig.letGo();
    }
}

TEST_CASE("a small movement on a number copies nothing, and so does coming back to where it began")
{
    for (const auto& kind : {clone, repeat})
        for (const float way : {3.0f, 5.0f, 8.0f, -8.0f, 9.0f, -9.0f}) {
            CAPTURE(kind.name);
            CAPTURE(way);
            NumberRig rig;
            rig.press(kind.button, rig.middleOf(1));
            if (std::abs(way) > 5) {
                rig.mouse.dragTo(rig.middleOf(1).translated(5, 0));
                rig.mouse.dragTo(rig.border(4));
            }
            rig.mouse.dragTo(rig.middleOf(1).translated(way, 0));
            rig.letGo();
            const bool isCopied = std::abs(way) >= 9;
            CHECK(rig.app.editor.canUndo() == isCopied);
            CHECK(rig.app.editor.song().order.size() == (isCopied ? 5 : 4));
        }
}

TEST_CASE("up and down count too for the way that a column has to go before it is copied")
{
    for (const auto& kind : {clone, repeat}) {
        CAPTURE(kind.name);
        NumberRig rig;
        const auto start = rig.border(2).translated(-3, 0); // At the right edge of the second number
        rig.press(kind.button, start);
        rig.mouse.dragTo(start.translated(5, 0));
        rig.mouse.dragTo(start.translated(2, 8));
        CHECK_FALSE(rig.line());
        rig.mouse.dragTo(start.translated(2, 40));
        CHECK(rig.line() == 2);
        rig.letGo();
        CHECK(rig.order() == textOf(withCopies(fourColumns, {1, 1}, 2, kind.copies)));
    }
}

TEST_CASE("the button is let go where the pointer is, also when no movement has told of it")
{
    NumberRig rig;
    rig.press(middle, rig.middleOf(1));
    rig.mouse.dragTo(rig.border(1));
    rig.mouse.releaseAt(rig.border(4));
    rig.deliverChanges();
    CHECK(rig.order() == textOf(withCopies(fourColumns, {1, 1}, 4, clone.copies)));

    rig.press(right, rig.middleOf(2));
    rig.mouse.dragTo(rig.middleOf(1));
    rig.mouse.releaseAt(rig.middleOf(0));
    rig.deliverChanges();
    CHECK(rig.app.workspace.group() == PlaceRange{0, 2});
}

TEST_CASE("keys and the Move/Copy button make no difference to a drag on a number")
{
    const auto expected = [](int button) {
        if (button == left)
            return textOf({{2, none, 3}, {0, 4}, {0, 1}, {5}}); // Moved, as ever
        return textOf(withCopies(fourColumns, {0, 0}, 3, button == middle ? clone.copies : repeat.copies));
    };
    for (const int button : {left, middle, right})
        for (const int keys : {0, int{Mods::ctrlModifier}, int{Mods::shiftModifier}, int{Mods::altModifier}})
            for (const auto action : {DragAction::move, DragAction::copy}) {
                CAPTURE(button);
                CAPTURE(keys);
                NumberRig rig;
                rig.app.workspace.setDragAction(action);
                rig.drag(button | keys, 0, button == left ? rig.middleOf(2) : rig.border(3));
                CHECK(rig.order() == expected(button));
            }
}

TEST_CASE("on a number, the first way of the right button decides, and it stays")
{
    NumberRig rig;
    const auto start = rig.middleOf(2);
    const auto go = [&](juce::Point<float> first, juce::Point<float> then) {
        rig.press(right, start);
        rig.mouse.dragTo(start + first);
        rig.mouse.dragTo(then);
        rig.letGo();
    };
    SUBCASE("to the right and then to the left, it repeats")
    {
        go({5, 0}, rig.border(1));
        CHECK(rig.order() == textOf(withCopies(fourColumns, {2, 2}, 1, repeat.copies)));
        CHECK_FALSE(rig.app.workspace.group());
    }
    SUBCASE("to the left and then to the right, it selects")
    {
        go({-5, 0}, rig.middleOf(3));
        CHECK(rig.order() == textOf(fourColumns));
        CHECK(rig.app.workspace.group() == PlaceRange{2, 3});
    }
    SUBCASE("four units to the left are enough")
    {
        go({-4, 0}, rig.border(4));
        CHECK(rig.order() == textOf(fourColumns));
        CHECK(rig.app.workspace.group() == PlaceRange{2, 3});
    }
    SUBCASE("up or down, it does nothing")
    {
        for (const float way : {-5.0f, 5.0f})
            for (const int to : {0, 3}) {
                go({0, way}, rig.middleOf(to));
                CHECK(rig.order() == textOf(fourColumns));
                CHECK_FALSE(rig.app.workspace.group());
                CHECK(rig.selected() == "1");
            }
    }
    SUBCASE("without a way, it is a click, which does nothing")
    {
        go({3, 0}, start.translated(0, 3));
        CHECK(rig.order() == textOf(fourColumns));
        CHECK(rig.selected() == "1");
    }
    CHECK(rig.app.editor.canUndo() == (rig.order() != textOf(fourColumns)));
}

TEST_CASE("a right drag to the left on the numbers selects a group, as GROUP does")
{
    NumberRig rig;
    rig.tap(OrderSlot{0, 1});
    const auto selectFrom = [&](int from, int to) {
        rig.press(right, rig.middleOf(from));
        rig.mouse.dragTo(rig.middleOf(from).translated(-5, 0));
        rig.mouse.dragTo(rig.middleOf(to));
    };
    selectFrom(3, 1);
    CHECK(rig.groupInView() == "2 3 4"); // Before the button is let go
    CHECK_FALSE(rig.app.workspace.group());
    CHECK_FALSE(rig.line());
    CHECK_FALSE(rig.onTop<songs::ColumnBox>());
    rig.letGo();
    CHECK(rig.app.workspace.group() == PlaceRange{1, 3});
    CHECK(rig.groupInView() == "2 3 4");
    CHECK(rig.deleteSays() == "DELETE 2-4");
    CHECK(test::find(rig.area, "Group").getButtonText() == "GROUP 2-4");
    CHECK(rig.selected() == "1:2"); // The frame stays, and the song does not change.
    CHECK_FALSE(rig.app.editor.canUndo());

    SUBCASE("another one begins a new group, also inside the old one")
    {
        selectFrom(2, 0);
        CHECK(rig.groupInView() == "1 2 3");
        rig.letGo();
        CHECK(rig.app.workspace.group() == PlaceRange{0, 2});
        selectFrom(1, 1); // A single column
        rig.letGo();
        CHECK(rig.app.workspace.group() == PlaceRange{1, 1});
    }
    SUBCASE("DELETE takes out the new group, also when a slot beside the old one was chosen last")
    {
        rig.app.workspace.togglePlay();
        rig.tap(OrderSlot{0, 3}); // Empty, so the group stays.
        CHECK(rig.deleteSays() == "DELETE");
        selectFrom(2, 1);
        rig.letGo();
        CHECK(rig.deleteSays() == "DELETE 2-3");
    }
    SUBCASE("Escape leaves the old one")
    {
        selectFrom(2, 0);
        rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
        CHECK(rig.groupInView() == "2 3 4");
        rig.letGo();
        CHECK(rig.app.workspace.group() == PlaceRange{1, 3});
    }
    SUBCASE("it ends the question of GROUP")
    {
        rig.SongRig::press("Group"); // Ends the old group.
        rig.SongRig::press("Group");
        rig.tap(3);
        CHECK(test::find(rig.area, "Group").getButtonText() == "Tap the last");
        selectFrom(2, 1);
        rig.letGo();
        CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
        CHECK(test::find(rig.area, "Group").getButtonText() == "GROUP 2-3");
        rig.tap(OrderSlot{1, 0}); // An ordinary tap
        CHECK(rig.selected() == "2:1");
        CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
    }
    SUBCASE("Loop repeats it, and the numbers show that already during the drag")
    {
        rig.app.workspace.setLooping(true);
        selectFrom(1, 0);
        CHECK(rig.numberInView(0).span == Span::loop);
        CHECK(rig.numberInView(3).span == Span::none);
        rig.letGo();
        CHECK(rig.app.workspace.loopedPlaces() == PlaceRange{0, 1});
        CHECK(rig.numberInView(1).span == Span::loop);
    }
}

TEST_CASE("the number of a column in the selected group copies the whole group, in the same order")
{
    // Pattern 0 stands in it twice, so its clones have one number between them.
    const PlaceRange group{0, 2};
    for (const auto& kind : {clone, repeat})
        for (int from = group.first; from <= group.last; ++from)
            for (int place = 0; place <= std::ssize(fourColumns); ++place) {
                CAPTURE(kind.name);
                CAPTURE(from);
                CAPTURE(place);
                NumberRig rig;
                rig.selectGroup(group.first, group.last);
                rig.press(kind.button, rig.middleOf(from));
                rig.mouse.dragTo(rig.middleOf(from).translated(5, 0));
                rig.mouse.dragTo(rig.border(place));
                CHECK(rig.line() == place);
                REQUIRE(rig.onTop<songs::ColumnBox>()); // Only this one hangs on the pointer.
                CHECK(rig.onTop<songs::ColumnBox>()->number.face().place == place + from);
                rig.letGo();

                CHECK(rig.order() == textOf(withCopies(fourColumns, group, place, kind.copies)));
                CHECK(rig.selected() == std::to_string(place + 3)); // The last of the new ones
                const bool isInside = place > group.first && place <= group.last;
                const int before = place == 0 ? 3 : 0;
                CHECK(rig.app.workspace.group() == PlaceRange{before, before + (isInside ? 5 : 2)});
                CHECK(rig.deleteSays() == (isInside ? "DELETE 1-6" : "DELETE"));

                rig.undo();
                CHECK(rig.order() == textOf(fourColumns));
                CHECK(rig.app.workspace.group() == group);
                CHECK_FALSE(rig.app.editor.canUndo());
            }
}

TEST_CASE("a number beside the selected group copies its own column, and the group stays")
{
    NumberRig rig;
    rig.selectGroup(0, 1);
    rig.drag(middle, 3, rig.border(0));
    CHECK(rig.order() == textOf(withCopies(fourColumns, {3, 3}, 0, clone.copies)));
    CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
}

TEST_CASE("what Copy has remembered stays when a column is copied by its number")
{
    NumberRig rig;
    rig.selectGroup(3, 3);
    rig.SongRig::press("Copy group");
    rig.drag(right, 0, rig.border(4));
    rig.SongRig::press("Paste group as repeats");
    CHECK(rig.order() == textOf(fourColumns) + " 00/01 05");
}

TEST_CASE("a cloned column can be changed without touching the first one, and a repeated one changes both")
{
    for (const auto& kind : {clone, repeat}) {
        CAPTURE(kind.name);
        NumberRig rig;
        rig.drag(kind.button, 1, rig.border(2));
        const auto patternIn = [&](int place) { return rig.patternAt({place, 2}); };
        const auto before = patternIn(1);
        CHECK(patternIn(2).slots == before.slots);
        rig.put(2 * tracksInPattern, 7, test::noteWith(70));
        CHECK(patternIn(2).slots != before.slots);
        CHECK((patternIn(1) == before) == (kind.button == middle));
    }
}

TEST_CASE("a column built from a repeat and two clones leaves the old one as it was")
{
    // As the first tester works: repeat a column, take two patterns out of the new one, and clone them back in.
    NumberRig rig({{0, 1, 2, 3}, {4}});
    const std::array before{rig.patternAt({0, 0}), rig.patternAt({0, 1}), rig.patternAt({0, 2}), rig.patternAt({0, 3})};
    rig.drag(right, 0, rig.border(1));
    REQUIRE(rig.order() == "00/01/02/03 00/01/02/03 04");
    for (const int row : {1, 2}) {
        rig.press(right, rig.middleOf(OrderSlot{1, row}));
        rig.letGo();
        rig.press(middle, rig.middleOf(OrderSlot{0, row}));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{1, row}));
        rig.letGo();
    }
    REQUIRE(rig.order() == "00/01/02/03 00/05/06/03 04");
    REQUIRE(rig.shown() == 1);
    rig.put(2 * tracksInPattern, 7, test::noteWith(70));
    CHECK(rig.patternAt({1, 2}).slots != before[2].slots);
    for (int row = 0; row < rowCount; ++row)
        CHECK(rig.patternAt({0, row}) == before[static_cast<size_t>(row)]);
}

TEST_CASE("while Loop repeats the column on screen, a copied column is not selected, and the music stays")
{
    for (const auto& kind : {clone, repeat})
        for (const int from : {1, 2})
            for (const int place : {0, 1, 2, 4}) {
                CAPTURE(kind.name);
                CAPTURE(from);
                CAPTURE(place);
                NumberRig rig;
                rig.tap(OrderSlot{1, 2});
                rig.app.workspace.setLooping(true);
                rig.app.workspace.togglePlay();
                rig.runSteps(5);
                const auto shown = rig.app.workspace.shownColumn().identity;
                rig.drag(kind.button, from, rig.border(place));
                CHECK(rig.order() == textOf(withCopies(fourColumns, {from, from}, place, kind.copies)));
                CHECK(rig.app.workspace.shownColumn().identity == shown);
                CHECK(rig.app.workspace.selectedRow() == 2);
                rig.runSteps(stepCount);
                CHECK(identityAt(rig.app.editor.song().order, rig.app.workspace.playhead().place) == shown);
            }
}

TEST_CASE("a copied column comes into view as a whole, and the song scrolls only at its edges meanwhile")
{
    Columns columns;
    for (int number = 0; number < 40; ++number)
        columns.push_back({number});
    NumberRig rig(columns);
    const auto& viewport = test::find<juce::Viewport>(rig.strip, "");
    const auto number = rig.middleOf(5);
    for (const auto& kind : {clone, repeat}) {
        CAPTURE(kind.name);
        const auto columnsBefore = rig.app.editor.song().order.size();
        rig.press(kind.button, number);
        rig.mouse.dragTo(number.translated(5, 0));
        const int before = viewport.getViewPositionX();
        const auto rightEdge = number.withX(static_cast<float>(viewport.getRight()));
        rig.mouse.dragTo(rightEdge.translated(-30, 0));
        CHECK(viewport.getViewPositionX() == before);
        for (int scrolled = 0; scrolled < 3; ++scrolled)
            rig.mouse.dragTo(rightEdge.translated(-3, 0));
        CHECK(viewport.getViewPositionX() > before);
        const auto place = rig.line();
        REQUIRE(place);
        rig.letGo();
        CHECK(rig.app.editor.song().order.size() == columnsBefore + 1);
        CHECK(rig.shown() == *place);
        CHECK(rig.strip.isInView(*place));
    }
}

TEST_CASE("a group can be drawn over the edge of the song's view")
{
    Columns columns;
    for (int number = 0; number < 40; ++number)
        columns.push_back({number});
    NumberRig rig(columns);
    rig.strip.turnPage(1);
    const auto& viewport = test::find<juce::Viewport>(rig.strip, "");
    int first = 0;
    while (!rig.strip.isInView(first))
        ++first;
    const auto start = rig.middleOf(first + 2);
    rig.press(right, start);
    rig.mouse.dragTo(start.translated(-5, 0));
    for (int scrolled = 0; scrolled < 200 && viewport.getViewPositionX() > 0; ++scrolled)
        rig.mouse.dragTo(start.withX(static_cast<float>(viewport.getX() - 40)));
    rig.letGo();
    CHECK(rig.app.workspace.group() == PlaceRange{0, first + 2});

    // Behind the last column there is nothing to select.
    rig.open(test::songWithColumns(fourColumns));
    rig.press(right, rig.middleOf(3));
    rig.mouse.dragTo(rig.middleOf(3).translated(-5, 0));
    rig.mouse.dragTo(rig.middleOf(8));
    rig.letGo();
    CHECK(rig.app.workspace.group() == PlaceRange{3, 3});
}

TEST_CASE("where whole columns have no room, no line shows, nothing changes, and the message says why")
{
    SUBCASE("500 columns")
    {
        NumberRig rig(Columns(mostOrderEntries - 1, {0}));
        rig.selectGroup(0, 1);
        for (const auto& kind : {clone, repeat}) {
            CAPTURE(kind.name);
            rig.ear.last.clear();
            rig.press(kind.button, rig.middleOf(0));
            rig.mouse.dragTo(rig.middleOf(0).translated(5, 0));
            rig.mouse.dragTo(rig.border(3));
            CHECK_FALSE(rig.line());
            rig.letGo();
            CHECK(rig.ear.last == "A song can have 500 columns at most.");
            CHECK_FALSE(rig.app.editor.canUndo());
        }
        rig.drag(right, 4, rig.border(3)); // One still fits.
        CHECK(rig.app.editor.song().order.size() == mostOrderEntries);
    }
    SUBCASE("1,000 patterns")
    {
        Columns columns;
        for (int number = 0; number < mostPatterns; number += 4)
            columns.push_back({number, number + 1, number + 2, number + 3});
        NumberRig rig(columns);
        rig.press(middle, rig.middleOf(0));
        rig.mouse.dragTo(rig.border(3));
        CHECK_FALSE(rig.line());
        rig.letGo();
        CHECK(rig.ear.last == "A song can have 1000 patterns at most.");
        CHECK_FALSE(rig.app.editor.canUndo());
        rig.drag(right, 0, rig.border(3)); // A repeat needs no new number.
        CHECK(rig.app.editor.song().order.size() == columns.size() + 1);
    }
}

TEST_CASE("behind the last column there is no number to drag")
{
    NumberRig rig;
    for (const int button : {middle, right})
        for (const int to : {0, 6}) {
            const auto start = rig.middleOf(5);
            rig.press(button, start);
            rig.mouse.dragTo(start.translated(to == 0 ? -5.0f : 5.0f, 0));
            rig.mouse.dragTo(rig.middleOf(to));
            CHECK(rig.groupInView().empty());
            rig.letGo();
            CHECK(rig.order() == textOf(fourColumns));
            CHECK_FALSE(rig.app.workspace.group());
        }
}

TEST_CASE("a change to the song ends a drag on a number")
{
    for (const int button : {middle, right})
        for (const float way : {5.0f, -5.0f}) {
            CAPTURE(button);
            CAPTURE(way);
            NumberRig rig;
            rig.press(button, rig.middleOf(2));
            rig.mouse.dragTo(rig.middleOf(2).translated(way, 0));
            rig.mouse.dragTo(rig.border(1));
            REQUIRE(rig.app.workspace.change(removeFromOrder(3, 1)));
            rig.deliverChanges();
            CHECK_FALSE(rig.line());
            CHECK(rig.groupInView().empty());
            rig.letGo();
            CHECK(rig.order() == "00/01 02/--/03 00/04");
            CHECK_FALSE(rig.app.workspace.group());
        }
}

TEST_CASE("while Clone waits in the grid of notes, no column is copied by its number")
{
    NumberRig rig;
    rig.app.workspace.tapSlot({0, 0});
    rig.app.workspace.pressClone();
    REQUIRE(rig.app.workspace.isCloning());
    for (const int button : {middle, right}) {
        rig.press(button, rig.middleOf(1));
        rig.mouse.dragTo(rig.middleOf(1).translated(5, 0));
        rig.mouse.dragTo(rig.border(4));
        CHECK_FALSE(rig.line());
        rig.letGo();
        CHECK(rig.order() == textOf(fourColumns));
        CHECK(rig.app.workspace.isCloning());
    }
}
