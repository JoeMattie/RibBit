// The song on the whole page: its slots are as large as those of the notes, and the mouse finds the right one wherever
// the song is scrolled, in a small, the usual and a wide window.

#include "../Messages.h"
#include "../HiddenWindow.h"
#include "SongRig.h"
#include "grid/GridArea.h"
#include "keyboard/Piano.h"

#include <algorithm>
#include <functional>
#include <type_traits>
#include <vector>

using namespace iconsequence;
using test::ColumnNumbers;
using test::SongRig;
using Columns = std::vector<ColumnNumbers>;
using Mods = juce::ModifierKeys;

namespace {
constexpr int left = Mods::leftButtonModifier, middle = Mods::middleButtonModifier, right = Mods::rightButtonModifier;
constexpr int withCtrl = left | Mods::ctrlModifier;
constexpr int none = -1, columnCount = 60;
constexpr int columnWidth = songs::ColumnBox::width;

// Every column has an empty slot in its third row.
Columns longSong()
{
    Columns columns;
    for (int number = 0; number < 3 * columnCount; number += 3)
        columns.push_back({number, number + 1, none, number + 2});
    return columns;
}
constexpr int freeNumber = 3 * columnCount; // For the first copy

int& at(Columns& columns, OrderSlot slot)
{
    return columns.at(static_cast<std::size_t>(slot.place)).at(static_cast<std::size_t>(slot.row));
}

template <typename Kind>
void collect(juce::Component& parent, std::vector<Kind*>& found)
{
    for (auto* child : parent.getChildren()) {
        if (auto* match = dynamic_cast<Kind*>(child))
            found.push_back(match);
        collect(*child, found);
    }
}

template <typename Kind>
Kind& onlyOneIn(juce::Component& parent)
{
    std::vector<Kind*> found;
    collect(parent, found);
    REQUIRE(found.size() == 1);
    return *found.front();
}

enum class Where { start, middle, end };

struct SongPage : SongRig {
    explicit SongPage(juce::Point<int> size) : SongRig(longSong())
    {
        page.setSize(size.x, size.y);
        window.setSize(size.x, size.y);
        deliverAll();
    }

    void scrollTo(Where where)
    {
        while (onPage.canTurnPage(-1))
            onPage.turnPage(-1);
        if (where == Where::middle)
            onPage.turnPage(1);
        while (where == Where::end && onPage.canTurnPage(1))
            onPage.turnPage(1);
    }

    songs::ColumnBox& box(int place)
    {
        std::vector<songs::ColumnBox*> all;
        collect(onPage, all);
        const auto found = std::ranges::find_if(
            all, [&](auto* column) { return !column->isAlwaysOnTop() && column->number.face().place == place; });
        REQUIRE_MESSAGE(found != all.end(), "Not in view: place ", place);
        return **found;
    }
    juce::Component& part(int place) { return box(place).number; }
    juce::Component& part(OrderSlot slot) { return box(slot.place).slots.at(static_cast<std::size_t>(slot.row)); }

    // What of it can be seen, in units of the strip. The names of the rows are beside the columns.
    juce::Rectangle<int> visible(const juce::Component& shownPart)
    {
        const auto& columns = onlyOneIn<juce::Viewport>(onPage);
        return onPage.getLocalArea(&shownPart, shownPart.getLocalBounds()).getIntersection(columns.getBounds());
    }
    template <typename Part>
    juce::Point<float> pointOn(Part target)
    {
        const auto area = visible(part(target));
        REQUIRE_FALSE(area.isEmpty());
        return area.toFloat().getCentre();
    }

    struct Seen {
        std::vector<int> whole, cutOff; // Places
        int cutLeft = 0, cutRight = 0;  // Units
    };
    Seen seen()
    {
        std::vector<songs::ColumnBox*> all;
        collect(onPage, all);
        std::erase_if(all, [](auto* column) { return column->isAlwaysOnTop(); });
        std::ranges::sort(all, {}, [](auto* column) { return column->number.face().place; });
        Seen result;
        for (const auto* column : all) {
            const int width = visible(*column).getWidth(), place = column->number.face().place;
            if (width == columnWidth)
                result.whole.push_back(place);
            else if (width > 0)
                result.cutOff.push_back(place);
            (result.whole.empty() ? result.cutLeft : result.cutRight) += width % columnWidth;
        }
        return result;
    }
    int viewWidth() { return onlyOneIn<juce::Viewport>(onPage).getWidth(); }

    bool isAtRest()
    {
        const auto now = seen();
        const int spare = viewWidth() % columnWidth;
        if (now.whole.empty() || std::ssize(now.whole) != viewWidth() / columnWidth ||
            now.cutLeft + now.cutRight != spare)
            return false;
        if (now.whole.front() == 0)
            return now.cutLeft == 0;
        if (now.whole.back() == std::ssize(app.editor.song().order))
            return now.cutRight == 0;
        return now.cutLeft == spare / 2;
    }

    // A real pointer moves to a place before its button goes down there, and a tooltip in the way closes.
    void movePointerTo(juce::Point<float> point)
    {
        window.releaseAt(onPage, point, time);
    }
    void click(int button, juce::Point<float> point, int millisecondsLater = 2000)
    {
        movePointerTo(point);
        window.button = Mods{button};
        window.clickAt(onPage, point, time += millisecondsLater);
        window.button = Mods{left};
        deliverAll();
    }
    // 2 when the last one was the second of a double click.
    static int clicksInARow() { return juce::Desktop::getInstance().getMainMouseSource().getNumberOfMultipleClicks(); }
    void drag(int keysAndButtons, juce::Point<float> from, juce::Point<float> to)
    {
        movePointerTo(from);
        window.button = Mods{keysAndButtons};
        window.pressAt(onPage, from, time += 2000);
        window.dragTo(onPage, to, time += 50);
        window.releaseAt(onPage, to, time += 50);
        window.button = Mods{left};
        deliverAll();
    }
    void turnWheel(float notches)
    {
        const juce::MouseWheelDetails wheel{.deltaX = 0,
                                            .deltaY = -notches * 60.0f / 256.0f,
                                            .isReversed = false,
                                            .isSmooth = false,
                                            .isInertial = false};
        window.turnWheelAt(onPage, onPage.getLocalBounds().toFloat().getCentre(), wheel, time += 2000);
    }
    // JUCE knows no fingers on a Mac, so from here on the mouse scrolls as a finger does.
    void useMouseAsFinger()
    {
        onPage.isFinger = [](const auto&) { return true; };
        onlyOneIn<juce::Viewport>(onPage).setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::all);
    }
    void swipe(juce::Point<float> from, int distance)
    {
        const auto to = from.translated(static_cast<float>(distance), 0);
        window.pressAt(onPage, from, time += 2000);
        window.dragTo(onPage, (from + to) / 2.0f, time += 16);
        window.dragTo(onPage, to, time += 16);
        // It rests before it is lifted, or the song would run on. JUCE hears only of a finger that moves a little.
        waitForTimers(40);
        const auto rested = to.translated(0, 0.1f);
        window.dragTo(onPage, rested, time += 40);
        window.releaseAt(onPage, rested, time += 16);
        deliverAll();
    }

    int position() { return onlyOneIn<juce::Viewport>(onPage).getViewPositionX(); }
    // In short steps, because one long wait can miss a timer when several run.
    static void waitAMoment()
    {
        for (int step = 0; step < 10; ++step)
            waitForTimers(25);
    }
    void checkStaysAt(int wanted)
    {
        CHECK(position() == wanted);
        waitAMoment();
        CHECK(position() == wanted);
    }

    // The song has become this one, the column on screen is whole, and one Undo takes it back.
    void checkChange(const Columns& expected, std::optional<int> placeOnScreen = {})
    {
        CHECK(order() == test::orderAsText(test::songWithColumns(expected)));
        if (placeOnScreen) {
            CHECK(shown() == *placeOnScreen);
            CHECK(onPage.isInView(*placeOnScreen));
        }
        undo();
        CHECK(order() == test::orderAsText(test::songWithColumns(longSong())));
        if (placeOnScreen)
            CHECK(onPage.isInView(shown()));
    }

    void deliverAll()
    {
        test::deliverMessages();
        deliverChanges();
    }

    PageView page{model};
    test::HiddenWindow window{page};
    songs::SongStrip& onPage = test::find<songs::SongStrip>(page, "Song");
    juce::int64 time = 10000;
};

constexpr juce::Point<int> smallest{960, 600}, usual{1280, 800}, wideWindow{2560, 1080};

// Calls it for some columns that can be seen, among them each that is cut off, and gives one far from the edges, too.
template <typename Check>
void everywhere(const Check& check)
{
    for (const auto size : {smallest, usual, wideWindow}) {
        CAPTURE(size.x);
        SongPage rig{size};
        for (const auto where : {Where::start, Where::middle, Where::end}) {
            CAPTURE(static_cast<int>(where));
            const auto page = [&] { rig.scrollTo(where); };
            page();
            REQUIRE(rig.isAtRest());
            const auto seen = rig.seen();
            for (const int place : {seen.whole.front(), seen.whole.at(seen.whole.size() - 3),
                                    seen.whole.at(seen.whole.size() - 2)}) {
                CAPTURE(place);
                page();
                check(rig, place, seen.whole.at(3), page);
            }

            // At a page stop the hint can be less than a screen pixel. Expose enough to hit either side.
            const auto between = [&] {
                page();
                rig.turnWheel(where == Where::end ? -0.4f : 0.4f);
            };
            between();
            const auto partial = rig.seen();
            REQUIRE(partial.cutOff.size() == 2);
            const auto checkEdge = [&](int place) {
                CAPTURE(place);
                between();
                check(rig, place, partial.whole.at(3), between);
            };
            if (where != Where::start)
                checkEdge(partial.cutOff.front());
            if (where != Where::end)
                checkEdge(partial.cutOff.back());
        }
    }
}
} // namespace

TEST_CASE("a long song opens at the first column and pages to the free place at the end")
{
    for (const auto size : {smallest, usual, wideWindow}) {
        CAPTURE(size.x);
        SongPage rig{size};
        const auto seen = rig.seen();
        REQUIRE(rig.isAtRest());
        CHECK(seen.whole.front() == 0);
        CHECK(seen.cutOff == std::vector{rig.viewWidth() / columnWidth});

        rig.onPage.turnPage(1);
        REQUIRE(rig.isAtRest());
        CHECK(rig.seen().whole.front() == seen.whole.back());
        rig.scrollTo(Where::end);
        REQUIRE(rig.isAtRest());
        CHECK(rig.seen().whole.back() == columnCount);
    }
}

TEST_CASE("resizing keeps patterns as large as notes and the same span of the song in view")
{
    SongPage rig{usual};
    const auto span = static_cast<double>(rig.viewWidth()) / columnWidth;
    const auto& grid = onlyOneIn<GridArea>(rig.page);
    const auto check = [&](juce::Point<int> size) {
        CAPTURE(size.x);
        CAPTURE(size.y);
        rig.page.setSize(size.x, size.y);
        const auto onScreen = [&](const juce::Component& part, juce::Rectangle<float> area) {
            return rig.page.getLocalArea(&part, area);
        };
        const auto& pattern = rig.part(OrderSlot{rig.shown(), 1});
        const auto inSong = onScreen(pattern, pattern.getLocalBounds().toFloat());
        const auto inGrid = onScreen(grid, grid.slotPlaces().slot({5, 3}));
        CHECK(inSong.getWidth() == doctest::Approx(inGrid.getWidth()).epsilon(0.0001));
        CHECK(inSong.getHeight() == doctest::Approx(inGrid.getHeight()).epsilon(0.0001));

        const auto& columns = onlyOneIn<juce::Viewport>(rig.onPage);
        const auto window = onScreen(columns, columns.getLocalBounds().toFloat());
        CHECK(window.getWidth() / inSong.getWidth() == doctest::Approx(span).epsilon(0.002));
        const auto& chosen = rig.box(rig.shown());
        CHECK(window.expanded(0.01f).contains(onScreen(chosen, chosen.getLocalBounds().toFloat())));
    };
    for (const auto where : {Where::start, Where::middle, Where::end}) {
        rig.page.setSize(usual.x, usual.y);
        rig.scrollTo(where);
        rig.click(left, rig.pointOn(rig.seen().whole.at(7)));
        const auto largest = windowSize::largest();
        for (int width = smallest.x; width <= largest.x; width += 8)
            check({width, width * 5 / 8});
        for (const juce::Point size : {juce::Point{640, 400}, {1366, 768}, {1920, 1080}, {3440, 1440}, {800, 1200}})
            check(size);
    }
}

TEST_CASE("a click finds the pattern or the number under it, and its column is whole then, also after a double click")
{
    everywhere([](SongPage& rig, int place, int, const auto& scrollBack) {
        const auto name = std::to_string(place + 1);
        const auto asBefore = rig.order();
        for (int row = 0; row < rowCount; ++row) {
            CAPTURE(row);
            const auto point = rig.pointOn(OrderSlot{place, row});
            const int position = rig.position();
            rig.click(left, point);
            const bool hasScrolled = rig.position() != position;
            CHECK(rig.selected() == name + ":" + std::to_string(row + 1));
            CHECK(rig.onPage.isInView(place));
            CHECK(rig.isAtRest());
            for (int again = 0; again < 2; ++again) { // Something else can lie there by now.
                rig.click(left, point, 100);
                CHECK(rig.clicksInARow() == again + 2);
            }
            CHECK(rig.selected() == name + ":" + std::to_string(row + 1));
            auto expected = longSong();
            if (at(expected, {place, row}) == none && !hasScrolled) // Two clicks on an empty slot
                at(expected, {place, row}) = freeNumber;
            CHECK(rig.order() == test::orderAsText(test::songWithColumns(expected)));
            if (rig.order() != asBefore)
                rig.undo();
            scrollBack();
        }
        rig.click(left, rig.pointOn(place));
        CHECK(rig.selected() == name);
        CHECK(rig.onPage.isInView(place));
        CHECK(rig.order() == asBefore);
    });
}

TEST_CASE("a right click deletes a filled pattern or repeats into an empty slot")
{
    everywhere([](SongPage& rig, int place, int chosen, const auto& scrollBack) {
        for (const auto row : {1, 2}) {
            CAPTURE(row);
            scrollBack();
            rig.click(left, rig.pointOn(OrderSlot{chosen, 0}));
            auto expected = longSong();
            const bool filled = at(expected, {place, row}) != none;
            at(expected, {place, row}) = filled ? none : at(expected, {chosen, 0});
            rig.click(right, rig.pointOn(OrderSlot{place, row}));
            const int selected = filled ? chosen : place;
            CHECK(rig.selected() == std::to_string(selected + 1) + ':' + std::to_string(filled ? 1 : row + 1));
            rig.checkChange(expected, selected);
        }
    });
}

TEST_CASE("a pattern can be dragged out of any column in view and into any, to move it and in every way that clones")
{
    everywhere([](SongPage& rig, int place, int other, const auto& scrollBack) {
        for (const auto& [from, to] : {std::pair{OrderSlot{other, 0}, OrderSlot{place, 3}},
                                       {OrderSlot{place, 0}, OrderSlot{other, 3}},
                                       {OrderSlot{other, 1}, OrderSlot{place, 2}}}) {
            CAPTURE(from.place);
            CAPTURE(to.row);
            scrollBack();
            auto moved = longSong();
            std::swap(at(moved, from), at(moved, to));
            rig.drag(left, rig.pointOn(from), rig.pointOn(to));
            rig.checkChange(moved, to.place);

            auto cloned = longSong();
            at(cloned, to) = freeNumber;
            for (const int button : {middle, withCtrl}) {
                scrollBack();
                rig.drag(button, rig.pointOn(from), rig.pointOn(to));
                rig.checkChange(cloned, to.place);
            }
        }
    });
}

TEST_CASE("a clone that is dropped between two columns gets one of its own there")
{
    everywhere([](SongPage& rig, int place, int other, const auto& scrollBack) {
        if (!rig.onPage.isInView(place))
            return;
        for (const float beside : {-7.0f, 0.0f, 7.0f}) { // A fifth of a slot on either side.
            CAPTURE(beside);
            scrollBack();
            const auto slot = rig.visible(rig.part(OrderSlot{place, 3})).toFloat();
            const auto border = slot.getCentre().withX(slot.getX() + beside);
            if (constexpr float scrollsLeftOf = 23 + 24; border.x < scrollsLeftOf) // The names, and the edge.
                continue;
            rig.drag(middle, rig.pointOn(OrderSlot{other, 0}), border);
            auto expected = longSong();
            expected.insert(expected.begin() + place, ColumnNumbers{none, none, none, freeNumber});
            rig.checkChange(expected, place);
        }
    });
}

TEST_CASE("a column can be dragged by its number out of any place in view and into any")
{
    everywhere([](SongPage& rig, int place, int other, const auto& scrollBack) {
        for (const auto& [from, to] : {std::pair{other, place}, {place, other}}) {
            CAPTURE(from);
            scrollBack();
            auto expected = longSong();
            const int shownBefore = rig.shown();
            const auto shownColumn = expected.at(static_cast<std::size_t>(shownBefore));
            const auto dragged = expected.at(static_cast<std::size_t>(from));
            expected.erase(expected.begin() + from);
            expected.insert(expected.begin() + to, dragged);
            const auto shownAfter = static_cast<int>(std::ranges::find(expected, shownColumn) - expected.begin());
            rig.drag(left, rig.pointOn(from), rig.pointOn(to));
            rig.checkChange(expected, shownAfter != shownBefore ? std::optional{shownAfter} : std::nullopt);
        }
    });
}

TEST_CASE("the wheel leaves the song exactly where it stops, also when someone scrolls, stops and scrolls on")
{
    struct Case {
        Where where;
        float notches;
    };
    for (const auto& [where, notches] : {Case{Where::start, 1}, {Where::middle, 1}, {Where::end, -1},
                                         {Where::middle, 0.004f}}) { // One unit, or a slow turn.
        CAPTURE(static_cast<int>(where));
        CAPTURE(notches);
        SongPage rig{usual};
        rig.scrollTo(where);
        const int from = rig.position();
        rig.turnWheel(notches);
        const int distance = rig.position() - from; // The same for each turn
        REQUIRE(distance != 0);
        REQUIRE((distance > 0) == (notches > 0));
        rig.checkStaysAt(from + distance);
        for (const int turns : {2, 3}) {
            CAPTURE(turns);
            rig.turnWheel(notches);
            rig.checkStaysAt(from + turns * distance);
        }
        rig.turnWheel(-notches);
        rig.checkStaysAt(from + 2 * distance);
    }
}

TEST_CASE("a finger leaves the song exactly where it stops, also after several swipes")
{
    for (const auto where : {Where::start, Where::middle, Where::end}) {
        CAPTURE(static_cast<int>(where));
        SongPage rig{usual};
        rig.useMouseAsFinger();
        rig.scrollTo(where);
        const int from = rig.position(), distance = where == Where::end ? -100 : 100;
        const auto start = rig.pointOn(OrderSlot{rig.seen().whole.at(4), 1});
        for (const int swipes : {1, 2, 3}) {
            CAPTURE(swipes);
            rig.swipe(start, -distance); // The song goes with the finger.
            rig.checkStaysAt(from + swipes * distance);
        }
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

namespace {
// Holds a pattern at an edge until the song has scrolled a little. Returns where the pointer is then.
float dragToEdge(SongPage& rig, bool isToTheRight)
{
    rig.scrollTo(Where::middle);
    const auto from = rig.pointOn(OrderSlot{rig.seen().whole.at(3), 0});
    const auto& columns = onlyOneIn<juce::Viewport>(rig.onPage);
    const int before = rig.position();
    rig.window.pressAt(rig.onPage, from, rig.time += 2000);
    const int edge = isToTheRight ? columns.getRight() - 14 : columns.getX() + 14; // It scrolls slowly there.
    rig.window.dragTo(rig.onPage, from.withX(static_cast<float>(edge)), rig.time += 50);
    REQUIRE(rig.position() != before);
    REQUIRE((rig.position() > before) == isToTheRight);
    REQUIRE_FALSE(rig.isAtRest());
    return static_cast<float>(edge);
}
} // namespace

TEST_CASE("after a drag at the edge, the song stays where it is when the drop chooses a column that is whole")
{
    for (const bool isToTheRight : {true, false}) {
        CAPTURE(isToTheRight);
        SongPage rig{usual};
        dragToEdge(rig, isToTheRight);
        const int place = rig.seen().whole.at(6);
        const auto target = rig.pointOn(OrderSlot{place, 3});
        rig.window.dragTo(rig.onPage, target, rig.time += 50);
        const int position = rig.position();
        SongPage::waitAMoment();
        CHECK(rig.position() == position); // While it is held, too
        rig.window.releaseAt(rig.onPage, target, rig.time += 50);
        rig.deliverAll();
        CHECK(rig.selected() == std::to_string(place + 1) + ":4");
        rig.checkStaysAt(position);
    }
}

TEST_CASE("after a drag at the edge that Escape ends, the song stays where it is")
{
    for (const bool isToTheRight : {true, false}) {
        CAPTURE(isToTheRight);
        SongPage rig{usual};
        dragToEdge(rig, isToTheRight);
        rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
        const int position = rig.position();
        const auto elsewhere = rig.pointOn(rig.seen().whole.at(4));
        rig.window.dragTo(rig.onPage, elsewhere, rig.time += 50);
        rig.window.releaseAt(rig.onPage, elsewhere, rig.time += 50);
        rig.deliverAll();
        CHECK_FALSE(rig.app.editor.canUndo());
        rig.checkStaysAt(position);
    }
}

TEST_CASE("after a drag at the edge, a drop on a column that is cut off brings that one in, and there the song stays")
{
    for (const bool isToTheRight : {true, false}) {
        CAPTURE(isToTheRight);
        SongPage rig{usual};
        const float edge = dragToEdge(rig, isToTheRight);
        const auto cutOff = rig.seen().cutOff;
        const int place = isToTheRight ? cutOff.back() : cutOff.front();
        const auto slot = rig.visible(rig.part(OrderSlot{place, 3})).toFloat();
        // In the outer fifth of a slot, it gets a column of its own there.
        const bool isBehind = !isToTheRight && slot.getRight() - edge < songs::SlotBox::width * 0.2f;
        const int landing = place + (isBehind ? 1 : 0);
        rig.window.releaseAt(rig.onPage, rig.pointOn(OrderSlot{place, 3}).withX(edge), rig.time += 50);
        rig.deliverAll();
        CHECK(rig.selected() == std::to_string(landing + 1) + ":4");
        CHECK(rig.onPage.isInView(landing));
        rig.checkStaysAt(rig.position());
    }
}

TEST_CASE("a click on a column that the wheel has left cut off brings it in as a whole, and there the song stays")
{
    for (const bool isAtTheLeft : {true, false}) {
        CAPTURE(isAtTheLeft);
        SongPage rig{usual};
        rig.scrollTo(Where::middle);
        rig.turnWheel(1);
        const auto cutOff = rig.seen().cutOff;
        REQUIRE(cutOff.size() == 2);
        const int place = isAtTheLeft ? cutOff.front() : cutOff.back();
        rig.click(left, rig.pointOn(OrderSlot{place, 0}));
        CHECK(rig.selected() == std::to_string(place + 1) + ":1");
        CHECK(rig.onPage.isInView(place));
        rig.checkStaysAt(rig.position());
    }
}

namespace {
constexpr int mostSteps = 2000; // To the other end of the song. A test that needs more has gone wrong.

// Chooses the first pattern of this column and then scrolls away with the wheel, a little beyond that end.
void chooseAndLeave(SongPage& rig, int place, Where where)
{
    rig.scrollTo(place < columnCount / 2 ? Where::start : Where::end);
    for (int turns = 0; !rig.onPage.isInView(place); ++turns) {
        REQUIRE(turns < mostSteps);
        rig.turnWheel(place < columnCount / 2 ? 1.0f : -1.0f);
    }
    rig.click(left, rig.pointOn(OrderSlot{place, 0}));
    rig.scrollTo(where);
    rig.turnWheel(where == Where::end ? -1.0f : 1.0f);
    REQUIRE_FALSE(rig.isAtRest());
    REQUIRE_FALSE(rig.onPage.isInView(place));
}

std::string firstPatternOf(int place)
{
    return std::to_string(place + 1) + ":1";
}
} // namespace

TEST_CASE("a pen click that takes out a column before the chosen one leaves the song where it is, and so does Redo")
{
    constexpr int gone = 3, chosen = 25;
    SongPage rig{usual};
    chooseAndLeave(rig, chosen, Where::start);
    const int position = rig.position();
    constexpr auto pen = juce::MouseInputSource::InputSourceType::pen;
    rig.window.button = Mods{right};
    for (const int row : {0, 1, 3}) {
        const auto point = rig.pointOn(OrderSlot{gone, row});
        rig.window.releaseAt(rig.onPage, point, rig.time, pen);
        rig.window.clickAt(rig.onPage, point, rig.time += 2000, pen);
        rig.deliverAll();
    }
    REQUIRE(rig.app.editor.song().order.size() == columnCount - 1);
    CHECK(rig.selected() == firstPatternOf(chosen - 1));
    rig.checkStaysAt(position);

    rig.undo(); // This does choose a column, the one that comes back.
    CHECK(rig.shown() == gone);
    CHECK(rig.onPage.isInView(gone));
    chooseAndLeave(rig, chosen, Where::start);
    rig.redo();
    CHECK(rig.selected() == firstPatternOf(chosen - 1));
    rig.checkStaysAt(position);
}

namespace {
// Drags a column by its number over the edge, until the song is scrolled to its end there. Returns how far it was
// scrolled when the button was let go.
int dragToEnd(SongPage& rig, int column, Where end)
{
    const auto number = rig.pointOn(column);
    const auto edge = number.withX(end == Where::end ? static_cast<float>(rig.onPage.getWidth()) + 40.0f : -40.0f);
    rig.window.pressAt(rig.onPage, number, rig.time += 2000);
    const int way = end == Where::end ? 1 : -1;
    for (int step = 0; rig.onPage.canTurnPage(way); ++step) { // JUCE hears only of a pointer that moves.
        REQUIRE(step < mostSteps);
        rig.window.dragTo(rig.onPage, edge.translated(0, step % 2 == 0 ? 0.0f : 0.1f), rig.time += 16);
    }
    const int position = rig.position();
    rig.window.releaseAt(rig.onPage, edge, rig.time += 50);
    rig.deliverAll();
    return position;
}

void play(SongPage& rig)
{
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    rig.deliverAll();
}
} // namespace

TEST_CASE("a column that is dragged over an edge and past the chosen one stays in view where it is dropped")
{
    struct Case {
        int from, to, chosen, chosenAfter;
        Where begin, end;
    };
    for (const auto& [from, to, chosen, chosenAfter, begin, end] :
         {Case{4, 59, 25, 24, Where::start, Where::end}, {55, 0, 30, 31, Where::end, Where::start}}) {
        CAPTURE(from);
        SongPage rig{usual};
        chooseAndLeave(rig, chosen, begin);
        const int position = dragToEnd(rig, from, end);
        CHECK(rig.selected() == firstPatternOf(chosenAfter));
        CHECK(rig.onPage.isInView(to));
        rig.checkStaysAt(position);

        rig.undo();
        CHECK(rig.selected() == firstPatternOf(chosen));
        rig.checkStaysAt(position);
        rig.redo();
        CHECK(rig.selected() == firstPatternOf(chosenAfter));
        rig.checkStaysAt(position);
    }
}

TEST_CASE("a note that makes a pattern in the chosen column leaves the song where it is, and so do Undo and Redo")
{
    constexpr int chosen = 25;
    constexpr OrderSlot emptySlot{chosen, 2};
    SongPage rig{usual};
    chooseAndLeave(rig, chosen, Where::start);
    const int position = rig.position();
    const auto hasPattern = [&rig] { return rig.app.workspace.shownColumn().at(emptySlot.row).has_value(); };

    const auto& grid = onlyOneIn<GridArea>(rig.page);
    const auto slot = grid.slotPlaces().slot({emptySlot.row * tracksInPattern, 4}).getCentre();
    rig.window.clickAt(grid, slot, rig.time += 2000);
    rig.deliverAll();
    const auto& piano = test::find<Piano>(rig.page, "Piano keys");
    const auto key = piano.getLocalBounds().toFloat().getBottomRight().translated(-5, -5);
    rig.window.clickAt(piano, key, rig.time += 2000);
    rig.deliverAll();
    REQUIRE(hasPattern());
    rig.checkStaysAt(position);
    rig.undo();
    REQUIRE_FALSE(hasPattern());
    rig.checkStaysAt(position);
    rig.redo();
    REQUIRE(hasPattern());
    rig.checkStaysAt(position);
}

namespace {
bool hasPatternIn(SongPage& rig, int row)
{
    return rig.app.workspace.shownColumn().at(row).has_value();
}

// A note in the empty row of the column on screen. What tells the rest of the page of it is still on its way.
void writeIntoEmptyRow(SongPage& rig, int row)
{
    const auto& grid = onlyOneIn<GridArea>(rig.page);
    const auto slot = grid.slotPlaces().slot({row * tracksInPattern, 4}).getCentre();
    rig.window.clickAt(grid, slot, rig.time += 2000);
    rig.deliverAll();
    REQUIRE_FALSE(hasPatternIn(rig, row));
    const auto& piano = test::find<Piano>(rig.page, "Piano keys");
    const auto key = piano.getLocalBounds().toFloat().getBottomRight().translated(-5, -5);
    rig.window.clickAt(piano, key, rig.time += 2000);
    REQUIRE(hasPatternIn(rig, row));
}

void type(SongPage& rig, int key, int modifiers)
{
    auto& grid = onlyOneIn<GridArea>(rig.page);
    REQUIRE(grid.keyPressed(juce::KeyPress{key, Mods{modifiers}, 0}, &grid));
}
void typeUndo(SongPage& rig)
{
    type(rig, 'z', Mods::commandModifier);
}
void typeRedo(SongPage& rig)
{
    type(rig, 'z', Mods::commandModifier | Mods::shiftModifier);
}

void changeTempo(SongPage& rig)
{
    auto& tempo = test::find<juce::Slider>(rig.page, "Tempo");
    tempo.setValue(tempo.getValue() + 7, juce::sendNotificationSync);
    rig.deliverAll();
}

template <typename Part>
void dragIntoCutOff(SongPage& rig, juce::Point<float> from, Part target, float fromItsLeft)
{
    rig.window.pressAt(rig.onPage, from, rig.time += 2000);
    if constexpr (std::is_same_v<Part, int>) {
        // Expose more of the target while keeping the grab near the left of the number.
        const auto& view = onlyOneIn<juce::Viewport>(rig.onPage);
        const int before = rig.position();
        rig.window.dragTo(rig.onPage, from.withX(static_cast<float>(view.getRight() - 2)), rig.time += 50);
        REQUIRE(rig.position() > before);
        REQUIRE_FALSE(rig.onPage.isInView(target));
    }
    const auto to = rig.pointOn(target).withX(static_cast<float>(rig.visible(rig.part(target)).getX()) + fromItsLeft);
    const int position = rig.position();
    rig.window.dragTo(rig.onPage, to, rig.time += 50);
    REQUIRE(rig.position() == position);
    rig.window.releaseAt(rig.onPage, to, rig.time += 50);
    rig.deliverAll();
}

constexpr int distant = 25, emptyRow = 2;
} // namespace

TEST_CASE("the column that plays is whole where a drag drops something, also after somebody has cut it off by hand")
{
    for (const bool isLooping : {false, true})
        for (const bool isColumnDragged : {true, false}) {
            CAPTURE(isLooping);
            CAPTURE(isColumnDragged);
            SongPage rig{usual};
            rig.app.workspace.setLooping(isLooping);
            rig.click(left, rig.pointOn(0));
            rig.app.workspace.togglePlay();
            rig.runSteps(1);
            rig.deliverAll();
            rig.turnWheel(0.1f);
            REQUIRE(rig.app.workspace.playhead().place == 0);
            REQUIRE_FALSE(rig.onPage.isInView(0));
            const auto partial = rig.seen().cutOff;
            REQUIRE(partial.size() == 2);
            const int target = partial.back();
            REQUIRE(target > 5);

            const auto number = rig.visible(rig.part(0)).toFloat();
            if (isColumnDragged)
                dragIntoCutOff(rig, number.getCentre().withX(number.getX() + 1), target, 2);
            else
                dragIntoCutOff(rig, rig.pointOn(OrderSlot{5, 0}), OrderSlot{0, emptyRow}, number.getWidth() - 9);
            CHECK(rig.shown() == (isColumnDragged ? target : 0));
            CHECK(hasPatternIn(rig, emptyRow) != isColumnDragged);
            CHECK(rig.app.workspace.playhead().place == rig.shown());
            CHECK(rig.onPage.isInView(rig.shown()));
            if (isLooping)
                continue;

            // Somebody has scrolled away from the music, and a drop does not make the song follow it again.
            const int position = rig.position(), nextPlace = rig.shown() + 1;
            rig.runSteps(stepCount);
            rig.deliverAll();
            REQUIRE(rig.app.workspace.playhead().place == nextPlace);
            CHECK(rig.position() == position);
        }
}

TEST_CASE("a clone that is dropped right beside the column that Loop repeats leaves the song where it is")
{
    for (const bool isBefore : {true, false}) {
        CAPTURE(isBefore);
        SongPage rig{usual};
        const float notches = isBefore ? 0.3f : 0.2f; // Keep the insertion point clear of the scrolling edge.
        rig.turnWheel(notches);
        const auto partial = rig.seen().cutOff;
        REQUIRE(partial.size() == 2);
        const int looped = isBefore ? partial.back() : partial.front();
        rig.click(left, rig.pointOn(OrderSlot{looped, 0}));
        rig.app.workspace.setLooping(true);
        play(rig);
        rig.scrollTo(Where::start);
        rig.turnWheel(notches);
        REQUIRE_FALSE(rig.onPage.isInView(looped));
        const int position = rig.position();

        const auto column = rig.visible(rig.part(OrderSlot{looped, emptyRow})).toFloat();
        const auto beside = column.getCentre().withX(isBefore ? column.getX() - 7 : column.getRight() + 7);
        rig.window.button = Mods{middle};
        rig.window.pressAt(rig.onPage, rig.pointOn(OrderSlot{8, 0}), rig.time += 2000);
        rig.window.dragTo(rig.onPage, beside, rig.time += 50);
        REQUIRE(rig.position() == position); // It is not so near the edge that the drag scrolls.
        rig.window.releaseAt(rig.onPage, beside, rig.time += 50);
        rig.window.button = Mods{left};
        rig.deliverAll();

        auto expected = longSong();
        expected.insert(expected.begin() + looped + (isBefore ? 0 : 1), ColumnNumbers{none, none, freeNumber});
        REQUIRE(rig.order() == test::orderAsText(test::songWithColumns(expected)));
        CHECK(rig.shown() == looped + (isBefore ? 1 : 0));
        CHECK(rig.app.workspace.playhead().place == rig.shown());
        rig.checkStaysAt(position);
        rig.runSteps(stepCount);
        rig.deliverAll();
        CHECK(rig.position() == position);
    }
}

TEST_CASE("Undo and Redo of a drag of the column that plays take the song along only while it follows the music")
{
    constexpr int from = 4, to = columnCount - 1;
    for (const bool isLooping : {false, true})
        for (const bool hasScrolledAway : {false, true}) {
            CAPTURE(isLooping);
            CAPTURE(hasScrolledAway);
            SongPage rig{usual};
            rig.app.workspace.setLooping(isLooping);
            rig.click(left, rig.pointOn(from));
            dragToEnd(rig, from, Where::end);
            play(rig);
            REQUIRE(rig.app.workspace.playhead().place == to);
            REQUIRE(rig.onPage.isInView(to));
            if (hasScrolledAway)
                rig.scrollTo(Where::middle);
            const int position = rig.position();

            const auto check = [&](int place) {
                CHECK(rig.shown() == place);
                CHECK(rig.app.workspace.playhead().place == place);
                CHECK(rig.onPage.isInView(place) != hasScrolledAway);
                if (hasScrolledAway)
                    rig.checkStaysAt(position);
            };
            rig.undo();
            check(from);
            rig.redo();
            check(to);
        }
}

TEST_CASE("what is refused in the strip right after a note leaves the song where it is")
{
    SongPage rig{usual};
    chooseAndLeave(rig, distant, Where::start);
    const int position = rig.position();
    writeIntoEmptyRow(rig, emptyRow);
    const auto before = rig.order();

    SUBCASE("a right click")
    {
        rig.window.button = Mods{right};
        rig.window.clickAt(rig.onPage, rig.pointOn(OrderSlot{2, 0}), rig.time += 20);
        rig.window.button = Mods{left};
    }
    SUBCASE("a drag of a pattern")
    {
        const auto to = rig.pointOn(OrderSlot{4, emptyRow});
        rig.window.pressAt(rig.onPage, rig.pointOn(OrderSlot{2, 0}), rig.time += 20);
        rig.window.dragTo(rig.onPage, to, rig.time += 20);
        rig.window.releaseAt(rig.onPage, to, rig.time += 20);
    }
    CHECK(rig.position() == position);
    rig.deliverAll();
    CHECK(rig.order() == before);
    CHECK(rig.shown() == distant);
    rig.checkStaysAt(position);
}

TEST_CASE("a drop that is refused leaves the chosen column cut off")
{
    SongPage rig{usual};
    rig.click(left, rig.pointOn(0));
    rig.turnWheel(0.2f);
    REQUIRE_FALSE(rig.onPage.isInView(0));
    const int position = rig.position();
    writeIntoEmptyRow(rig, emptyRow);
    const auto before = rig.order();

    const auto width = static_cast<float>(rig.visible(rig.part(0)).getWidth());
    dragIntoCutOff(rig, rig.pointOn(OrderSlot{5, 0}), OrderSlot{0, 0}, width - 2);
    CHECK(rig.order() == before);
    rig.checkStaysAt(position);
}

TEST_CASE("two Undos or two Redos in one go scroll only when one of them chooses something")
{
    SongPage rig{usual};
    chooseAndLeave(rig, distant, Where::start);
    const int position = rig.position();

    SUBCASE("a note that has made a pattern, and the tempo")
    {
        writeIntoEmptyRow(rig, emptyRow);
        rig.deliverAll();
        changeTempo(rig);
        rig.scrollTo(Where::start);
        rig.turnWheel(1.0f);
        REQUIRE(rig.position() == position);

        typeUndo(rig);
        typeUndo(rig);
        rig.deliverAll();
        REQUIRE_FALSE(hasPatternIn(rig, emptyRow));
        rig.checkStaysAt(position);
        typeRedo(rig);
        typeRedo(rig);
        rig.deliverAll();
        REQUIRE(hasPatternIn(rig, emptyRow));
        rig.checkStaysAt(position);
    }
    SUBCASE("another number for the chosen pattern, and the tempo")
    {
        const auto before = rig.order();
        const auto& up = test::find(rig.page, "Increase pattern number");
        REQUIRE(up.isShowing());
        rig.window.clickAt(up, up.getLocalBounds().toFloat().getCentre(), rig.time += 2000);
        rig.deliverAll();
        REQUIRE(rig.order() != before);
        changeTempo(rig);
        rig.scrollTo(Where::start);
        typeUndo(rig);
        typeUndo(rig);
        rig.deliverAll();
        REQUIRE(rig.order() == before);
        CHECK(rig.onPage.isInView(distant));
    }
}

TEST_CASE("scrolling from one grid into the selection in the other never edits the song")
{
    for (const auto size : {smallest, usual}) {
        CAPTURE(size.x);
        SongPage rig{size};
        const OrderSlot pattern{3, 0};
        rig.click(left, rig.pointOn(pattern));
        auto& grid = onlyOneIn<GridArea>(rig.page);
        constexpr SlotPosition note{0, 0};
        rig.app.workspace.select(SlotRect::single(note));
        rig.deliverAll();
        const auto before = rig.app.editor.snapshot();
        const juce::MouseWheelDetails up{0, 60.0f / 256.0f, false, true, false};
        auto inertia = up;
        inertia.isInertial = true;
        SUBCASE("into the Note Grid")
        {
            rig.window.turnWheelAt(rig.onPage, rig.pointOn(OrderSlot{3, 1}), up, rig.time += 16);
            const auto point = grid.slotPlaces().slot(note).getCentre();
            rig.window.turnWheelAt(grid, point, up, rig.time += 16);
            rig.window.turnWheelAt(grid, point, inertia, rig.time += 16);
        }
        SUBCASE("into the Pattern Grid")
        {
            rig.window.turnWheelAt(grid, grid.slotPlaces().slot({0, 1}).getCentre(), up, rig.time += 16);
            rig.window.turnWheelAt(rig.onPage, rig.pointOn(pattern), up, rig.time += 16);
            rig.window.turnWheelAt(rig.onPage, rig.pointOn(pattern), inertia, rig.time += 16);
        }
        CHECK(rig.app.editor.snapshot() == before);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}
