// Where the song comes to rest, as a rule and on the strip.

#include "SongRig.h"
#include "songs/Scrolling.h"

#include <algorithm>
#include <array>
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

bool keepsWhole(const Scrolling& song, int position, int rest)
{
    for (int place = position / column; place < song.places && place * column < position + song.window; ++place)
        if (isWhole(song, place, position) && !isWhole(song, place, rest))
            return false;
    return true;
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

TEST_CASE("from anywhere the song goes on to the next rest in its way, and without a way it hides nothing")
{
    for (const int window : windows)
        for (const int columns : {1, 2, 17, 18, 19, 40, 100}) {
            const Scrolling song{.places = columns + 1, .window = window};
            CAPTURE(window);
            CAPTURE(columns);
            bool isRight = true;
            for (int position = 0; position <= endOf(song); ++position) {
                const int left = song.restAfter(position, -1), right = song.restAfter(position, 1);
                isRight = isRight && isRest(song, left) && isRest(song, right) && left <= position && position <= right;
                for (int between = left + 1; between < right; ++between)
                    isRight = isRight && !isRest(song, between);
                const int nearest = song.restAfter(position, 0);
                const bool leftKeeps = keepsWhole(song, position, left);
                const bool rightKeeps = keepsWhole(song, position, right);
                const int closest = leftKeeps && rightKeeps
                                        ? (position - left < right - position ? left : right)
                                        : (leftKeeps ? left : right);
                isRight = isRight && (nearest == left || nearest == right) && nearest == closest;
                for (int place = position / column; place < song.places && place * column < position + window; ++place)
                    isRight = isRight && (!isWhole(song, place, position) || isWhole(song, place, nearest));
            }
            CHECK(isRight);
        }
}

TEST_CASE("a drop with no direction glides the shortest way to a rest that keeps every whole column")
{
    const Scrolling longSong{.places = 41, .window = onPage};

    // At 40 the rule went to 68, 28 units to the right. The rest at 29 is 11 units to the left and keeps every
    // whole column.
    CHECK(longSong.restAfter(40, 0) == 29);
    CHECK(longSong.restAfter(40, -1) == 29);
    CHECK(longSong.restAfter(40, 1) == 68);
    CHECK(longSong.restAfter(70, -1) == 68);
    CHECK(longSong.restAfter(70, 1) == 107);
    CHECK(longSong.restAfter(68, 0) == 68);

    // Around the start, 17 whole columns at 14 allow either rest, and at 15 the nearer one changes.
    CHECK(longSong.restAfter(1, 0) == 0);
    CHECK(longSong.restAfter(14, 0) == 0);
    CHECK(longSong.restAfter(15, 0) == 29);
    // Between 29 and 68 the nearer side changes at 49, and at 58 only the right rest keeps 18 whole columns.
    CHECK(longSong.restAfter(48, 0) == 29);
    CHECK(longSong.restAfter(49, 0) == 68);
    CHECK(longSong.restAfter(57, 0) == 68);
    CHECK(longSong.restAfter(58, 0) == 68);
    // At the end the last rest is 877. The rest at 848 is nearer before 863.
    CHECK(longSong.restAfter(859, 0) == 848);
    CHECK(longSong.restAfter(862, 0) == 848);
    CHECK(longSong.restAfter(863, 0) == 877);

    // An even tie goes to the later rest, as the rule already did.
    const Scrolling tied{.places = 41, .window = 1000};
    CHECK(tied.restAfter(586, 0) == 599);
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
        int pages, cutOff;
    };
    for (const auto& [where, pages, cutOff] : {Case{"at the start", 0, 18},
                                               {"in the middle, on the left", 1, 16},
                                               {"in the middle, on the right", 1, 35},
                                               {"at the end", 9, 42}})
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
                REQUIRE(rig.isAtRest());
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

TEST_CASE("the song lies at rest however its length changes at the end, and every new column is whole")
{
    LongSong rig(16);
    rig.tap(15);
    for (int place = 16; place < 24; ++place) {
        rig.press("New");
        rig.checkShown(place);
    }
    for (int place = 22; place >= 15; --place) {
        rig.undo();
        rig.checkShown(place);
    }
}

TEST_CASE("another song is shown from the column that it opens with")
{
    LongSong rig;
    rig.toEnd();
    rig.open(test::songPlaying(LongSong::numbersUpTo(70)));
    rig.checkShown(0);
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
    CHECK_FALSE(rig.app.editor.song().order.at(25).at(0));
    CHECK(rig.position() == before);
}
