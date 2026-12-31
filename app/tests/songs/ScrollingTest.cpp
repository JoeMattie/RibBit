// Where the song comes to rest, as a rule and on the strip.

#include "SongRig.h"
#include "songs/Scrolling.h"

#include "core/edit/SongCommands.h"

#include <algorithm>
#include <array>
#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using songs::Scrolling;
using test::SongRig;

namespace {
constexpr int column = look::size::slotWidth;

// The page has the same width for the song in a window of any size. The others show that the rule does not depend on
// it.
constexpr int onPage = 722;
constexpr std::array windows{onPage, 2 * column + 1, 300, 18 * column, 1000};

struct Seen {
    int cutLeft = 0, whole = 0, cutRight = 0; // Units, places, units

    static Seen at(const Scrolling& song, int position)
    {
        Seen seen;
        for (int place = position / column; place * column < position + song.window && place < song.places; ++place) {
            const int from = std::max(place * column, position);
            const int shown = std::min((place + 1) * column, position + song.window) - from;
            if (shown == column)
                ++seen.whole;
            else
                (from == position ? seen.cutLeft : seen.cutRight) += shown;
        }
        return seen;
    }
};

bool isWhole(const Scrolling& song, int place, int position)
{
    return position <= place * column && (place + 1) * column <= position + song.window;
}

int endOf(const Scrolling& song)
{
    return std::max(song.places * column - song.window, 0);
}

bool isRest(const Scrolling& song, int position)
{
    const auto seen = Seen::at(song, position);
    if (position == 0 || position == endOf(song))
        return true;
    const int more = seen.cutRight - seen.cutLeft; // An odd number of units does not go evenly on two sides.
    return position > 0 && position < endOf(song) && (more == 0 || more == 1) && seen.whole == song.window / column;
}

std::vector<Scrolling> allSongs(int window)
{
    std::vector<Scrolling> songs;
    for (int columns = 1; columns <= mostOrderEntries; ++columns)
        songs.push_back({.places = columns + 1, .window = window});
    return songs;
}

// Rests and what lies around them, and the ends.
std::vector<int> somePositions(const Scrolling& song)
{
    std::vector<int> positions{0, endOf(song)};
    for (int step = 1; step < 12; ++step) {
        const int rest = song.restWith(song.places * step / 12);
        for (const int beside : {-20, -1, 0, 1, 17})
            positions.push_back(std::clamp(rest + beside, 0, endOf(song)));
    }
    return positions;
}
} // namespace

TEST_CASE("the first column is whole at the start, the last place at the end, and in between both sides are cut alike")
{
    for (const int window : windows)
        for (const auto& song : allSongs(window)) {
            CAPTURE(window);
            CAPTURE(song.places);
            bool isRight = song.restWith(0) == 0 && song.restWith(song.places) == endOf(song);
            for (int first = 0; first < song.places; ++first) {
                const int position = song.restWith(first);
                const bool isAtAnEnd = position == 0 || position == endOf(song);
                isRight = isRight && isRest(song, position) && isWhole(song, first, position) &&
                          (isAtAnEnd || !isWhole(song, first - 1, position));
            }
            CHECK(isRight);
        }

    const Scrolling longSong{.places = 41, .window = onPage};
    const auto check = [&](int position, Seen wanted) {
        const auto seen = Seen::at(longSong, position);
        CHECK(seen.cutLeft == wanted.cutLeft);
        CHECK(seen.whole == wanted.whole);
        CHECK(seen.cutRight == wanted.cutRight);
    };
    check(longSong.restWith(0), {0, 18, 20});  // Half of the next one.
    check(longSong.restWith(1), {10, 18, 10}); // A quarter on each side.
    check(longSong.restWith(20), {10, 18, 10});
    check(longSong.restWith(40), {20, 18, 0});
}

TEST_CASE("the place to show is whole, with the next one when the strip follows playback")
{
    for (const int window : windows)
        for (const auto& song : allSongs(window)) {
            CAPTURE(window);
            CAPTURE(song.places);
            bool isRight = true;
            for (const int position : somePositions(song))
                for (const bool withNext : {false, true})
                    for (int place = 0; place < song.places; ++place) {
                        const int shown = song.restToShow(place, position, withNext);
                        const bool needsNext = withNext && place + 1 < song.places;
                        const bool stays = isWhole(song, place, position) &&
                                           (!needsNext || isWhole(song, place + 1, position));
                        isRight = isRight && isWhole(song, place, shown) && stays == (shown == position);
                        if (needsNext)
                            isRight = isRight && isWhole(song, place + 1, shown);
                        if (stays || window < 3 * column)
                            continue;
                        const bool showsNext = place + 1 == song.places || isWhole(song, place + 1, shown);
                        const bool showsBefore = place == 0 || isWhole(song, place - 1, shown);
                        isRight = isRight && isRest(song, shown) && (withNext ? showsNext : showsBefore || showsNext);
                    }
            CHECK(isRight);
        }
}

TEST_CASE("page by page every column comes by, and one of them stays each time")
{
    for (const auto& song : allSongs(onPage)) {
        CAPTURE(song.places);
        bool isRight = true;
        for (const int way : {1, -1}) {
            const int start = way > 0 ? 0 : endOf(song), end = endOf(song) - start;
            int position = start;
            for (int pages = 0; position != end && pages < song.places; ++pages) {
                const int next = song.restAfterPage(position, way);
                bool hasOneOfBefore = false;
                for (int place = 0; place < song.places; ++place)
                    hasOneOfBefore = hasOneOfBefore || (isWhole(song, place, position) && isWhole(song, place, next));
                isRight = isRight && hasOneOfBefore && (next - position) * way > 0;
                position = next;
            }
            isRight = isRight && position == end && song.restAfterPage(position, way) == position;
        }
        CHECK(isRight);
    }
}

TEST_CASE("from any place in between, an arrow button leaves no column out and stops at a rest")
{
    for (const int window : windows)
        for (const int columns : {1, 2, 17, 18, 19, 40, 100}) {
            const Scrolling song{.places = columns + 1, .window = window};
            CAPTURE(window);
            CAPTURE(columns);
            bool isRight = true;
            for (int position = 0; position <= endOf(song); ++position) {
                int first = 0, last = song.places - 1;
                while (!isWhole(song, first, position))
                    ++first;
                while (!isWhole(song, last, position))
                    --last;
                const int left = song.restAfterPage(position, -1), right = song.restAfterPage(position, 1);
                isRight = isRight && isRest(song, left) && isRest(song, right) && left <= position && position <= right;
                isRight = isRight && (first == 0 || isWhole(song, first - 1, left));
                isRight = isRight && (last == song.places - 1 || isWhole(song, last + 1, right));
            }
            CHECK(isRight);
        }
}

namespace {
struct LongSong : SongRig {
    explicit LongSong(int columns = 60) : SongRig(numbersUpTo(columns)) {}

    static std::vector<int> numbersUpTo(int columns)
    {
        std::vector<int> numbers;
        for (int number = 0; number < columns; ++number)
            numbers.push_back(number);
        return numbers;
    }

    int places() const { return static_cast<int>(app.editor.song().order.size()) + 1; }
    Scrolling scrolling() const { return {.places = places(), .window = onPage}; }

    int position()
    {
        for (int place = 0;; ++place)
            if (auto* box = columnInView(place))
                return place * column - (strip.getLocalPoint(box, juce::Point{0, 0}).x - besideNames());
    }
    bool isAtRest() { return isRest(scrolling(), position()); }

    // The column is on screen, as a whole, and the song lies as it does at rest.
    void checkShown(int place)
    {
        CHECK(shown() == place);
        CHECK(strip.isInView(place));
        CHECK(isAtRest());
    }

    // As the wheel and a finger do.
    void scrollByHand(int position) { test::find<juce::Viewport>(strip, "").setViewPosition(position, 0); }
    void toStart() { turnPages(-1); }
    void toEnd() { turnPages(1); }

    // Any point of the column that can be seen.
    juce::Point<float> visiblePartOf(const juce::Component& box)
    {
        const auto inWindow = strip.getLocalBounds().withTrimmedLeft(besideNames());
        const auto part = strip.getLocalArea(&box, box.getLocalBounds()).getIntersection(inWindow);
        REQUIRE_FALSE(part.isEmpty());
        return part.toFloat().getCentre();
    }
    void tapVisiblePartOf(const juce::Component& box)
    {
        mouse.press(visiblePartOf(box));
        mouse.release();
        deliverChanges();
    }

private:
    int besideNames() const { return strip.getWidth() - onPage; }
    void turnPages(int way)
    {
        while (strip.canTurnPage(way))
            strip.turnPage(way);
    }
};
} // namespace

TEST_CASE("a click on a column that is cut off brings it in as a whole, also when it was on screen before")
{
    struct Case {
        const char* where;
        int pages, beyond, cutOff;
    };
    for (const auto& [where, pages, beyond, cutOff] : {Case{"at the start", 0, 0, 18},
                                                       {"a little after the start, on the left", 0, 10, 0},
                                                       {"a little after the start, on the right", 0, 10, 18},
                                                       {"in the middle, on the left", 1, 0, 16},
                                                       {"in the middle, on the right", 1, 0, 35},
                                                       {"in between, on the left", 1, 15, 17},
                                                       {"in between, on the right", 1, 15, 35},
                                                       {"at the end", 9, 0, 42},
                                                       {"a little before the end", 9, -10, 42}})
        for (const bool isNumber : {true, false})
            for (const bool wasShown : {true, false}) {
                CAPTURE(where);
                CAPTURE(isNumber);
                CAPTURE(wasShown);
                LongSong rig;
                if (wasShown)
                    rig.app.workspace.showPlace(cutOff);
                rig.toStart();
                for (int page = 0; page < pages; ++page)
                    rig.strip.turnPage(1);
                rig.scrollByHand(rig.position() + beyond);
                REQUIRE(rig.isAtRest() == (beyond == 0));
                REQUIRE_FALSE(rig.strip.isInView(cutOff));
                auto* box = rig.columnInView(cutOff);
                rig.tapVisiblePartOf(isNumber ? static_cast<juce::Component&>(box->number) : box->slots[0]);
                rig.checkShown(cutOff);
                CHECK(rig.selected() == std::to_string(cutOff + 1) + (isNumber ? "" : ":1"));
            }
}

TEST_CASE("what NEW, CLONE, REPEAT, Undo and Redo go to is whole, wherever the song was scrolled")
{
    for (const char* button : {"New", "Clone", "Repeat"})
        for (const int from : {0, 16, 17, 18, 35, 58, 59})
            for (const bool isPattern : {true, false}) {
                CAPTURE(button);
                CAPTURE(from);
                CAPTURE(isPattern);
                LongSong rig;
                rig.app.workspace.selectInOrder(from, isPattern ? std::optional(0) : std::nullopt);
                rig.checkShown(from);
                const auto away = [&] { from < 30 ? rig.toEnd() : rig.toStart(); };
                away();
                rig.press(button);
                rig.checkShown(from + 1);
                away();
                rig.undo();
                rig.checkShown(std::min(from + 1, 59)); // The one that takes its place.
                away();
                rig.redo();
                rig.checkShown(from + 1);
            }
}

TEST_CASE("a pattern that comes into the chosen empty slot, or leaves it, brings its column in")
{
    for (const int place : {3, 18, 50}) {
        CAPTURE(place);
        LongSong rig;
        rig.app.workspace.selectInOrder(place, 2);
        const auto away = [&] { place < 30 ? rig.toEnd() : rig.toStart(); };
        away();
        rig.press("New");
        rig.checkShown(place);
        away();
        rig.undo();
        rig.checkShown(place);
        away();
        rig.redo();
        rig.checkShown(place);
        away();
        rig.press("Delete");
        rig.checkShown(place);
    }
}

TEST_CASE("however the length of the song changes at the end, the chosen column is whole and the song stays inside")
{
    LongSong rig(16);
    const auto checkInside = [&](int place) {
        CHECK(rig.shown() == place);
        CHECK(rig.strip.isInView(place));
        CHECK(rig.position() >= 0);
        CHECK(rig.position() <= endOf(rig.scrolling()));
    };
    rig.tap(15);
    for (int place = 16; place < 24; ++place) {
        rig.press("New");
        checkInside(place);
    }
    for (int place = 22; place >= 15; --place) {
        rig.undo();
        checkInside(place);
    }
}

TEST_CASE("the song moves only as far as it must when columns come and go out of view")
{
    LongSong rig;
    rig.tap(3);
    const int inBetween = 500, end = endOf(rig.scrolling());
    const auto change = [&rig](const Command& command) {
        REQUIRE(rig.app.workspace.change(command));
        rig.deliverChanges();
    };
    rig.scrollByHand(inBetween);
    change(removeFromOrder(50));
    CHECK(rig.position() == inBetween);
    change(addColumn(50));
    CHECK(rig.position() == inBetween);

    for (const int beforeTheEnd : {0, 5, column, column + 5}) {
        CAPTURE(beforeTheEnd);
        rig.scrollByHand(end - beforeTheEnd);
        change(removeFromOrder(50));
        CHECK(rig.position() == std::min(end - beforeTheEnd, end - column));
        change(addColumn(50));
        CHECK(rig.position() == std::min(end - beforeTheEnd, end - column));
    }
}

TEST_CASE("another song is shown from the column that it opens with, wherever the one before was scrolled")
{
    for (const int before : {0, 10, 500, 1657}) {
        CAPTURE(before);
        LongSong rig;
        rig.scrollByHand(before);
        rig.open(test::songPlaying(LongSong::numbersUpTo(70)));
        rig.checkShown(0);
        CHECK(rig.position() == 0);
        const auto seen = Seen::at(rig.scrolling(), rig.position());
        CHECK(seen.whole == 18);
        CHECK(seen.cutRight == 20); // Half of column 19
    }
}

TEST_CASE("a right click far from the chosen column leaves the song where it is")
{
    LongSong rig;
    rig.tap(OrderSlot{3, 0});
    rig.strip.turnPage(1);
    const int before = rig.position();
    rig.mouse.held = juce::ModifierKeys::rightButtonModifier;
    rig.tap(OrderSlot{25, 2});
    CHECK(rig.app.editor.song().order.at(25).at(2));
    rig.tap(OrderSlot{25, 0});
    CHECK(rig.app.editor.song().order.at(25).at(0) == rig.app.editor.song().order.at(3).at(0));
    CHECK(rig.position() == before);
}

namespace {
constexpr int chosen = 30;
constexpr int left = juce::ModifierKeys::leftButtonModifier, right = juce::ModifierKeys::rightButtonModifier;

void choose(LongSong& rig)
{
    rig.scrollByHand(chosen * column - 300);
    rig.tap(OrderSlot{chosen, 0});
}
void penClick(LongSong& rig, OrderSlot slot)
{
    rig.mouse.usePen();
    rig.mouse.held = right;
    rig.tap(slot);
    rig.mouse.held = left;
    rig.mouse.source = juce::Desktop::getInstance().getMainMouseSource();
}

// Something that is done to other columns and gives the chosen one another number.
struct Renumbering {
    std::string name;
    std::function<void(LongSong&)> before; // Anything that comes before the choice.
    std::function<void(LongSong&)> act;
    bool needsGroup = false; // For itself, so there can be no other one.
};
const std::vector<Renumbering> renumberings{
    {"a pen click", [](auto&) {}, [](auto& rig) { penClick(rig, {3, 0}); }},
    {"Redo of a pen click",
     [](auto& rig) {
         penClick(rig, {3, 0});
         rig.undo();
     },
     [](auto& rig) { rig.redo(); }},
    {"DELETE of a group", [](auto&) {}, [](auto& rig) { rig.press("Delete"); }, true},
    {"Redo of DELETE of a group",
     [](auto& rig) {
         rig.selectGroup(1, 2);
         rig.press("Delete");
         rig.undo();
     },
     [](auto& rig) { rig.redo(); }},
    {"Undo of NEW",
     [](auto& rig) {
         rig.tap(2);
         rig.press("New");
     },
     [](auto& rig) { rig.undo(); }},
    {"Undo of CLONE",
     [](auto& rig) {
         rig.tap(OrderSlot{1, 0});
         rig.press("Clone");
     },
     [](auto& rig) { rig.undo(); }},
    {"Undo of a drag",
     [](auto& rig) {
         rig.scrollByHand(chosen * column - 300);
         rig.drag(chosen - 3, chosen + 3);
     },
     [](auto& rig) { rig.undo(); }},
};
} // namespace

TEST_CASE("the song stays where it is when the chosen column only gets another number")
{
    for (const auto& renumbering : renumberings)
        for (const bool hasGroup : {false, true}) {
            CAPTURE(renumbering.name);
            CAPTURE(hasGroup);
            LongSong rig;
            renumbering.before(rig);
            choose(rig);
            rig.toStart();
            if (renumbering.needsGroup)
                rig.selectGroup(1, 2);
            else if (hasGroup) { // It gets other numbers, too.
                rig.toEnd();
                rig.selectGroup(50, 51);
            }
            rig.scrollByHand(5);
            const Identity before = rig.app.workspace.shownColumn().identity;
            const int number = rig.shown();
            renumbering.act(rig);
            CHECK(rig.app.workspace.shownColumn().identity == before);
            CHECK(rig.shown() != number);
            CHECK(rig.position() == 5);
        }
}

TEST_CASE("another number for the chosen pattern brings its column in, and so do Undo and Redo")
{
    for (const std::string button : {"Higher pattern number", "Lower pattern number"}) {
        CAPTURE(button);
        LongSong rig;
        choose(rig);
        rig.toStart();
        rig.press(button);
        rig.checkShown(chosen);
        rig.toStart();
        rig.undo();
        rig.checkShown(chosen);
        rig.toStart();
        rig.redo();
        rig.checkShown(chosen);
    }
}

TEST_CASE("the chosen column is whole where a drag drops it, also where another one was cut off")
{
    LongSong rig;
    rig.tap(4);
    rig.scrollByHand(5);
    constexpr int cutOff = 18;
    REQUIRE_FALSE(rig.strip.isInView(cutOff));
    rig.mouse.press(rig.middleOf(4));
    rig.mouse.dragTo(rig.visiblePartOf(rig.columnInView(cutOff)->number));
    REQUIRE_FALSE(rig.strip.isInView(cutOff));
    rig.mouse.release();
    rig.deliverChanges();
    rig.checkShown(cutOff);
}
