#include "SongRig.h"
#include "shell/PageView.h"

#include "core/edit/InstrumentCommands.h"
#include "core/edit/SongCommands.h"

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <utility>

using namespace iconsequence;
using test::ColumnNumbers;
using test::SongRig;

namespace {
using Span = songs::NumberFace::Span;

const std::vector<ColumnNumbers> threeColumns{{0, 1}, {2, -1, 3}, {0, 4}};
const juce::Colour pink{0xffe040a0};

// A clock for the portions of the chips that moves only when a test says so, as PressClock does for presses.
double chipClockNow = 0.0;
double chipClockEach = 4.0;
int chipClockCalls = 0;
double chipClockMilliseconds()
{
    chipClockNow += chipClockEach;
    ++chipClockCalls;
    return chipClockNow;
}

class ChipClock final {
public:
    explicit ChipClock(double millisecondsEach)
    {
        chipClockNow = 0.0;
        chipClockEach = millisecondsEach;
        chipClockCalls = 0;
        SongsArea::millisecondsNow = chipClockMilliseconds;
    }
    ~ChipClock() { SongsArea::millisecondsNow = before; }

    ChipClock(const ChipClock&) = delete;
    ChipClock& operator=(const ChipClock&) = delete;

private:
    double (*const before)() = SongsArea::millisecondsNow;
};

// Lets timers go until a portion of the chips has been drawn, and says whether one came. On a slow computer JUCE calls
// a timer again at once, so there can be a few of them.
bool nextPortion(int milliseconds = 5000)
{
    const int before = chipClockCalls;
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds{milliseconds};
    while (chipClockCalls == before && std::chrono::steady_clock::now() < end) {
        juce::Thread::sleep(1);
        juce::Timer::callPendingTimersSynchronously();
    }
    return chipClockCalls != before;
}

// A song whose patterns all change with Decay. Every column holds four patterns.
Song chipSong(int columns, double decay = 300.0)
{
    std::vector<ColumnNumbers> all;
    int number = 0;
    for (int column = 0; column < columns; ++column) {
        all.push_back({number, number + 1, number + 2, number + 3});
        number += 4;
    }
    Song song = test::songWithColumns(all);
    song.instruments.front().controls = {{"sustain", 0.0}, {"decay", decay}};
    return song;
}

// Twice as large as on the page.
juce::Image pictureOf(const songs::SlotFace& face)
{
    songs::SlotBox box;
    box.show(face);
    return box.createComponentSnapshot(box.getLocalBounds(), true, 2.0f);
}

bool areSamePictures(const juce::Image& first, const juce::Image& second)
{
    for (int y = 0; y < first.getHeight(); ++y)
        for (int x = 0; x < first.getWidth(); ++x)
            if (first.getPixelAt(x, y) != second.getPixelAt(x, y))
                return false;
    return true;
}

// Two chips with these fills.
bool looksLike(const juce::FillType& one, const juce::FillType& other)
{
    return areSamePictures(pictureOf({.slot = {0, 0}, .number = 7, .fill = one}),
                           pictureOf({.slot = {0, 0}, .number = 7, .fill = other}));
}

std::vector<int> longSong(int positions)
{
    std::vector<int> numbers;
    for (int place = 0; place < positions; ++place)
        numbers.push_back(place);
    return numbers;
}

int placeOf(const SongRig& rig, int number)
{
    const auto& order = rig.app.editor.song().order;
    const auto found =
        std::ranges::find_if(order, [&](const Column& column) { return column.holds(test::numbered(number)); });
    return static_cast<int>(found - order.begin());
}

int boxesMade(juce::Component& parent)
{
    int count = 0;
    for (auto* child : parent.getChildren())
        count += (dynamic_cast<songs::ColumnBox*>(child) ? 1 : 0) + boxesMade(*child);
    return count;
}
} // namespace

TEST_CASE("each column has its number, and a slot for each row with its pattern number")
{
    SongRig rig(threeColumns);
    CHECK(rig.boxesInView() == "00/01 02/--/03 00/04");
    auto* box = rig.columnInView(1);
    CHECK(box->number.getTitle() == "Column 2");
    CHECK(box->slots[0].getTitle() == "Column 2, row A, tracks 1 to 4, pattern 2A");
    CHECK(box->slots[1].getTitle() == "Column 2, row B, tracks 5 to 8, empty");
    CHECK(box->slots[2].getTitle() == "Column 2, row C, tracks 9 to 12, pattern 3C");
}

TEST_CASE("behind the last column there are only empty places, which screen readers leave out")
{
    SongRig rig(threeColumns);
    CHECK(rig.numberInView(2).isInSong);
    CHECK_FALSE(rig.numberInView(3).isInSong);
    CHECK_FALSE(rig.slotInView({3, 0}).number);
    CHECK(rig.columnInView(2)->slots[0].isAccessible());
    CHECK_FALSE(rig.columnInView(3)->slots[0].isAccessible());
    CHECK_FALSE(rig.columnInView(3)->number.isAccessible());
    rig.tap(5);
    rig.tap(OrderSlot{5, 1});
    CHECK(rig.selected() == "1");
}

TEST_CASE("a song opens with its whole first column selected")
{
    SongRig rig(threeColumns);
    CHECK(rig.selected() == "1");
    CHECK(rig.selectedInView() == "1");
    CHECK(rig.slotInView({0, 0}).isSelected);
    CHECK(rig.slotInView({0, 1}).isSelected);
    CHECK_FALSE(rig.slotInView({0, 2}).isSelected); // Empty, so it stays dark.
}

TEST_CASE("a tap on a pattern selects only that one, and a tap on the number the whole column")
{
    SongRig rig(threeColumns);
    rig.tap(OrderSlot{1, 2});
    CHECK(rig.selected() == "2:3");
    CHECK(rig.selectedInView() == "2:3");
    CHECK(rig.numberInView(1).isShown);
    CHECK_FALSE(rig.numberInView(1).isSelected);
    rig.tap(1);
    CHECK(rig.selected() == "2");
    CHECK(rig.selectedInView() == "2");
    rig.tap(OrderSlot{1, 1}); // An empty slot, where NEW can put a pattern.
    CHECK(rig.selected() == "2:2");
    CHECK(rig.selectedInView() == "2:2");
}

TEST_CASE("a pattern is a chip in its own colour, lit from above")
{
    const auto picture = pictureOf({.slot = {0, 0}, .number = 7, .fill = pink});
    const auto at = [&](int y) { return picture.getPixelAt(12, y); }; // Beside the number.
    CHECK(std::abs(at(14).getRed() - pink.getRed()) <= 2);
    CHECK(std::abs(at(14).getGreen() - pink.getGreen()) <= 2);
    CHECK(std::abs(at(14).getBlue() - pink.getBlue()) <= 2);
    CHECK(at(2).getPerceivedBrightness() > at(14).getPerceivedBrightness() + 0.05f);
    CHECK(at(41).getPerceivedBrightness() < at(14).getPerceivedBrightness() - 0.1f);
}

TEST_CASE("a chip shows the colours of its pattern's notes at every place, and changes with them")
{
    SongRig rig({{0, 1}, {0, -1, 0}});
    const auto fill = [&](OrderSlot slot) { return rig.slotInView(slot).fill; };
    const auto before = fill({0, 0});
    REQUIRE(before.isTiledImage());
    CHECK(fill({1, 0}) == before);
    CHECK(fill({1, 2}) == before); // In another row.
    const auto ofOther = fill({0, 1});
    CHECK(ofOther != before);

    rig.app.workspace.change(setSlot(0, {2, 16}, Note{.pitch = Pitch{100}}));
    rig.deliverChanges();
    const auto after = fill({0, 0});
    CHECK(after != before);
    CHECK(fill({1, 2}) == after);
    CHECK(fill({0, 1}) == ofOther);

    rig.undo();
    CHECK(fill({0, 0}) != after);
    CHECK(looksLike(fill({0, 0}), before));
}

TEST_CASE("a chip changes at once with a held note, a paste, undo and redo, also while the song plays")
{
    SongRig rig({{0, 1}});
    SUBCASE("while the song plays")
    {
        rig.app.workspace.togglePlay();
        rig.runSteps(3);
    }
    SUBCASE("while it stands still") {}

    const auto shown = [&rig] { return rig.slotInView({0, 0}).fill; };
    const auto change = [&rig](const Command& command) {
        REQUIRE(rig.app.workspace.change(command));
        rig.deliverChanges();
    };
    const auto oneNote = shown();

    change(setSlot(0, {0, 12}, Stop{}));
    const auto held = shown();
    CHECK_FALSE(looksLike(held, oneNote));

    const auto& song = rig.app.editor.song();
    change(pasteSlots(0, {2, 0}, copySlots(slotsOf(song, song.order.front()), SlotRect{0, 0, 1, 13})));
    const auto pasted = shown();
    CHECK_FALSE(looksLike(pasted, held));

    rig.undo();
    CHECK(looksLike(shown(), held));
    rig.undo();
    CHECK(looksLike(shown(), oneNote));
    rig.redo();
    rig.redo();
    CHECK(looksLike(shown(), pasted));
}

namespace {
// For what comes 0.15 seconds after a control rests. A busy computer gets a second.
void waitUntil(SongRig& rig, const std::function<bool()>& hasCome)
{
    for (int wait = 0; wait < 10 && !hasCome(); ++wait)
        rig.waitForTimers(100);
}
} // namespace

TEST_CASE("the chips follow a control 0.15 seconds after its last movement, and not while it goes on")
{
    auto song = test::songPlaying({0, 1});
    song.instruments.front().controls = {{"sustain", 0.0}, {"decay", 300.0}};
    SongRig rig(song);
    SUBCASE("while the song plays")
    {
        rig.app.workspace.togglePlay();
        rig.runSteps(1);
    }
    SUBCASE("while it stands still") {}

    const auto shown = [](SongRig& songs) { return songs.slotInView({1, 0}).fill; };
    const auto turn = [&rig](double decay) {
        REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "decay", decay)));
        rig.deliverChanges();
    };
    const auto before = shown(rig);
    using Clock = std::chrono::steady_clock;
    bool goesOn = true; // On a busy computer, the wait between two movements can be so long that it is a rest.
    for (int movement = 1; movement <= 8 && goesOn; ++movement) {
        const auto last = Clock::now();
        turn(1000.0 * movement);
        rig.waitForTimers(40);
        rig.runSteps(1);
        goesOn = Clock::now() - last < std::chrono::milliseconds{120};
        if (goesOn)
            CHECK(shown(rig) == before);
    }
    turn(9000.0);
    waitUntil(rig, [&] { return shown(rig) != before; });
    const auto after = shown(rig);
    CHECK_FALSE(looksLike(after, before));
    SongRig opened(rig.app.editor.song());
    CHECK(looksLike(after, shown(opened)));

    rig.app.workspace.change(setSlot(1, {0, 1}, Note{.pitch = Pitch{100}})); // A note does not wait.
    rig.deliverChanges();
    CHECK_FALSE(looksLike(shown(rig), after));
}

TEST_CASE("the chips wait for 0.15 seconds, however busy the screen was before, and no longer because the song plays")
{
    using Clock = std::chrono::steady_clock;
    auto song = test::songPlaying({0, 1});
    song.instruments.front().controls = {{"sustain", 0.0}, {"decay", 300.0}};
    SongRig rig(song);
    const auto shown = [&rig] { return rig.slotInView({1, 0}).fill; };
    rig.app.workspace.togglePlay();

    for (int round = 0; round < 8; ++round) {
        CAPTURE(round);
        juce::Thread::sleep(60 + 25 * round); // What JUCE's timers count too.
        const auto before = shown();
        const auto start = Clock::now();
        const auto waited = [start] { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); };
        const double decay = round % 2 == 0 ? 9000.0 : 300.0;
        REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "decay", decay)));
        rig.deliverChanges();
        while (shown() == before && waited() < 5000) {
            rig.waitForTimers(3);
            rig.runSteps(1); // The strip shows each step.
        }
        REQUIRE(shown() != before);
        CHECK(waited() > 148); // JUCE counts in whole milliseconds.
    }
}

TEST_CASE("a pattern without notes is grey, and so is one that was just made")
{
    SongRig rig({{0, 1}});
    rig.app.workspace.change(clearSlots(0, SlotRect::wholeTrack(0)));
    rig.deliverChanges();
    CHECK(rig.slotInView({0, 0}).fill == juce::FillType{look::colour::pattern});
    CHECK(rig.slotInView({0, 1}).fill.isTiledImage());
    rig.tap(OrderSlot{0, 1});
    rig.press("New");
    CHECK(rig.slotInView({1, 1}).fill == juce::FillType{look::colour::pattern});
}

TEST_CASE("the number is white on every chip")
{
    const auto brightest = [](const juce::Image& picture) {
        float most = 0;
        for (int y = 8; y < picture.getHeight() - 10; ++y)
            for (int x = 20; x < picture.getWidth() - 20; ++x)
                most = std::max(most, picture.getPixelAt(x, y).getPerceivedBrightness());
        return most;
    };
    for (const auto colour : {look::colour::pattern, juce::Colour{0xffffd060}, juce::Colour{0xff104030}})
        CHECK(brightest(pictureOf({.slot = {0, 0}, .number = 88, .fill = colour})) > 0.99f);
}

TEST_CASE("a selected pattern keeps what fills its chip and gets a green frame")
{
    SongRig rig(threeColumns);
    rig.tap(OrderSlot{0, 1});
    const auto fillBefore = rig.slotInView({0, 0}).fill;
    rig.tap(OrderSlot{0, 0});
    CHECK(rig.slotInView({0, 0}).isSelected);
    CHECK(rig.slotInView({0, 0}).fill == fillBefore);

    juce::Image halves{juce::Image::RGB, songs::SlotBox::width, songs::SlotBox::height, true};
    halves.clear(halves.getBounds(), pink);
    halves.clear(halves.getBounds().withTrimmedLeft(halves.getWidth() / 2), juce::Colours::blue);
    for (const juce::FillType& fill : {juce::FillType{pink}, juce::FillType{halves, {}}}) {
        const auto inTheMiddleOf = [](const juce::Image& picture, int x) { return picture.getPixelAt(x, 17); };
        const auto plain = pictureOf({.slot = {0, 0}, .number = 7, .fill = fill});
        const auto selected = pictureOf({.slot = {0, 0}, .number = 7, .fill = fill, .isSelected = true});
        const int last = plain.getWidth() - 1;
        for (const int x : {4, last - 4}) // Between the edge and the inside of the frame.
            CHECK(inTheMiddleOf(selected, x) == look::colour::active);
        for (const int x : {12, last - 12})
            CHECK(inTheMiddleOf(selected, x) == inTheMiddleOf(plain, x));
    }
}

TEST_CASE("only what is selected looks different, and not the other places of its pattern")
{
    SongRig rig({{0, 2}, {1}, {0, 2}, {1}, {0}, {2, 0}});
    constexpr int columns = 6;
    const auto pictures = [&] {
        std::map<std::pair<int, int>, juce::Image> all;
        for (int place = 0; place < columns; ++place)
            for (int row = 0; row < rowCount; ++row) {
                auto& box = rig.columnInView(place)->slots.at(static_cast<std::size_t>(row));
                all[{place, row}] = box.createComponentSnapshot(box.getLocalBounds(), true, 2.0f);
            }
        return all;
    };
    rig.tap(OrderSlot{5, 3}); // An empty slot, so nothing else can be marked.
    const auto plain = pictures();
    // As in "3:1 3:2", in the order of the columns.
    const auto marked = [&] {
        std::string found;
        for (const auto& [slot, picture] : pictures())
            if (slot != std::pair{5, 3} && !areSamePictures(picture, plain.at(slot)))
                found += (found.empty() ? "" : " ") + std::to_string(slot.first + 1) + ":" +
                         std::to_string(slot.second + 1);
        return found;
    };
    REQUIRE(marked().empty());

    rig.tap(OrderSlot{2, 0});
    CHECK(marked() == "3:1");
    CHECK(rig.columnInView(2)->slots[0].getDescription() == "selected");
    CHECK(rig.columnInView(0)->slots[0].getDescription().isEmpty());
    rig.tap(2);
    CHECK(marked() == "3:1 3:2");
    rig.tap(OrderSlot{0, 0});
    rig.app.workspace.togglePlay();
    rig.runSteps(20);
    CHECK(marked() == "1:1");
    rig.runSteps(stepCount);
    CHECK(marked() == "2:1"); // The frame goes along with the music.
}

TEST_CASE("the strip marks a selected group from its first to its last column")
{
    SongRig rig({0, 1, 2, 3, 4});
    rig.selectGroup(1, 3);
    const auto face = [&](int place) { return rig.numberInView(place); };
    CHECK(face(0).span == Span::none);
    CHECK((face(1).span == Span::group && face(1).spanStarts && !face(1).spanEnds));
    CHECK((face(2).span == Span::group && !face(2).spanStarts && !face(2).spanEnds));
    CHECK((face(3).span == Span::group && !face(3).spanStarts && face(3).spanEnds));
    CHECK(face(4).span == Span::none);
    CHECK(rig.columnInView(2)->number.getDescription() == "in the selected group");
}

TEST_CASE("the strip marks what Loop repeats")
{
    SongRig rig({0, 1, 2});
    rig.tap(1);
    CHECK(rig.numberInView(1).span == Span::none);
    rig.app.workspace.setLooping(true);
    const auto face = rig.numberInView(1);
    CHECK((face.span == Span::loop && face.spanStarts && face.spanEnds));
    CHECK(rig.numberInView(0).span == Span::none);
    rig.app.workspace.setLooping(false);
    CHECK(rig.numberInView(1).span == Span::none);
}

TEST_CASE("the strip follows undo and redo of every kind of change")
{
    SongRig rig(threeColumns);
    const auto check = [&](const std::string& before, const std::string& after) {
        CHECK(rig.boxesInView() == after);
        rig.undo();
        CHECK(rig.boxesInView() == before);
        rig.redo();
        CHECK(rig.boxesInView() == after);
        CHECK(rig.boxesInView() == rig.order());
    };
    rig.tap(OrderSlot{0, 0});
    rig.press("New");
    check("00/01 02/--/03 00/04", "00/01 05 02/--/03 00/04");
    rig.press("Higher pattern number");
    check("00/01 05 02/--/03 00/04", "00/01 06 02/--/03 00/04");
    rig.drag(1, 3);
    check("00/01 06 02/--/03 00/04", "00/01 02/--/03 00/04 06");
    rig.drag(OrderSlot{0, 1}, OrderSlot{1, 1});
    check("00/01 02/--/03 00/04 06", "00 02/01/03 00/04 06");
    rig.press("Delete");
    check("00 02/01/03 00/04 06", "00 02/--/03 00/04 06");
}

TEST_CASE("a dragged column shows where it will land, and lands there")
{
    SongRig rig({{0}, {1, 5}, {2}, {3}, {4}});
    rig.mouse.press(rig.middleOf(1));
    rig.mouse.dragTo(rig.middleOf(3));
    CHECK(rig.boxesInView() == "00 02 03 __/__/__/__ 04");
    CHECK(rig.order() == "00 01/05 02 03 04"); // Nothing has changed yet.
    rig.mouse.dragTo(rig.middleOf(2));
    CHECK(rig.boxesInView() == "00 02 __/__/__/__ 03 04");
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.boxesInView() == "00 02 01/05 03 04");
    CHECK(rig.order() == "00 02 01/05 03 04");
    CHECK(rig.selected() == "1"); // Dragging a column does not choose what is on screen.
    rig.undo();
    CHECK(rig.order() == "00 01/05 02 03 04");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a pattern dragged onto an empty slot moves there, in any row, and is then selected")
{
    SongRig rig(threeColumns);
    rig.mouse.press(rig.middleOf(OrderSlot{0, 1}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{1, 3}));
    CHECK(rig.boxesInView() == "00 02/--/03/__ 00/04");
    CHECK(rig.order() == "00/01 02/--/03 00/04");
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.order() == "00 02/--/03/01 00/04");
    CHECK(rig.boxesInView() == rig.order());
    CHECK(rig.selected() == "2:4");
    rig.undo();
    CHECK(rig.order() == "00/01 02/--/03 00/04");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a pattern dragged onto another one swaps with it, in any row")
{
    SongRig rig(threeColumns);
    rig.mouse.press(rig.middleOf(OrderSlot{0, 1}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{1, 2}));
    CHECK(rig.boxesInView() == "00/03 02/--/__ 00/04"); // The other one already shows where it goes.
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.order() == "00/03 02/--/01 00/04");
    CHECK(rig.selected() == "2:3");
}

TEST_CASE("a pattern can be dragged behind the last column")
{
    SongRig rig(threeColumns);
    rig.drag(OrderSlot{0, 1}, OrderSlot{3, 2});
    CHECK(rig.order() == "00 02/--/03 00/04 --/--/01");
    CHECK(rig.selected() == "4:3");
}

TEST_CASE("a column goes away with its last pattern, and what was dragged stays selected")
{
    SongRig rig({{0}, {1}, {-1, 2}});
    rig.mouse.press(rig.middleOf(OrderSlot{0, 0}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 0}));
    CHECK(rig.boxesInView() == "-- 01 __/02");
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.order() == "01 00/02");
    CHECK(rig.selected() == "2:1");
}

TEST_CASE("dragging between two empty slots leaves the song unchanged")
{
    SongRig rig(threeColumns);
    rig.drag(OrderSlot{1, 1}, OrderSlot{0, 2});
    CHECK(rig.order() == "00/01 02/--/03 00/04");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a column can be dragged to both ends, and further out than the strip")
{
    SongRig rig({0, 1, 2, 3});
    rig.drag(2, 0);
    CHECK(rig.order() == "02 00 01 03");
    rig.drag(0, 3);
    CHECK(rig.order() == "00 01 03 02");

    rig.mouse.press(rig.middleOf(1));
    rig.mouse.dragTo({-500.0f, 300.0f});
    rig.mouse.release();
    CHECK(rig.order() == "01 00 03 02");
    rig.mouse.press(rig.middleOf(1));
    rig.mouse.dragTo({5000.0f, -100.0f});
    rig.mouse.release();
    CHECK(rig.order() == "01 03 02 00");
}

TEST_CASE("the column on screen stays on screen when another one is dragged")
{
    SongRig rig({0, 1, 2, 3});
    rig.tap(OrderSlot{2, 0});
    rig.drag(0, 3);
    CHECK(rig.selected() == "2:1");
    CHECK(rig.order() == "01 02 03 00");
    rig.drag(1, 0);
    CHECK(rig.selected() == "1:1");
}

TEST_CASE("letting go where the drag began changes nothing")
{
    SongRig rig({0, 1, 2});
    const auto thereAndBack = [&](auto from, auto to) {
        rig.mouse.press(rig.middleOf(from));
        rig.mouse.dragTo(rig.middleOf(to));
        rig.mouse.dragTo(rig.middleOf(from));
        rig.mouse.release();
        CHECK(rig.order() == "00 01 02");
        CHECK(rig.selected() == "1");
        CHECK_FALSE(rig.app.editor.canUndo());
    };
    thereAndBack(1, 2);
    thereAndBack(OrderSlot{1, 0}, OrderSlot{2, 2});
}

TEST_CASE("a click that slips a little is still a tap")
{
    SongRig rig({0, 1, 2});
    rig.mouse.press(rig.middleOf(1));
    rig.mouse.dragTo(rig.middleOf(1) + juce::Point{3.0f, 0.0f});
    rig.mouse.release();
    CHECK(rig.selected() == "2");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("what is held at the edge scrolls the strip, to the last and to the first column")
{
    for (const bool isPattern : {false, true}) {
        CAPTURE(isPattern);
        SongRig rig(longSong(100));
        const auto middle = [&](int place) {
            return isPattern ? rig.middleOf(OrderSlot{place, 0}) : rig.middleOf(place);
        };
        const auto isGap = [&](int place) { return rig.slotInView({place, 0}).isGap; };
        const auto leftEdge = middle(0) - juce::Point{15.0f, 0.0f};
        const auto rightEdge = leftEdge.withX(static_cast<float>(rig.strip.getWidth()) - 4.0f);

        rig.mouse.press(middle(2));
        rig.mouse.dragTo(rightEdge);
        rig.mouse.hold(5000);
        const int last = isPattern ? 100 : 99; // A pattern can also go behind the last column.
        CHECK(isGap(last));
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(placeOf(rig, 2) == 99);

        rig.mouse.press(middle(99));
        rig.mouse.dragTo(leftEdge);
        rig.mouse.hold(5000);
        CHECK(isGap(0) != isPattern); // So near the edge, a pattern gets a column of its own.
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(placeOf(rig, 2) == 0);
    }
}

TEST_CASE("a drag ends when the order changes under it")
{
    SongRig rig({0, 1, 2, 3});
    rig.press("Repeat");
    rig.mouse.press(rig.middleOf(4));
    rig.mouse.dragTo(rig.middleOf(1));
    rig.undo();
    CHECK(rig.boxesInView() == "00 01 02 03");
    rig.mouse.dragTo(rig.middleOf(2));
    rig.mouse.release();
    CHECK(rig.order() == "00 01 02 03");
}

TEST_CASE("a drag ends when undo swaps two equal columns under it")
{
    for (const bool deliverBeforeRelease : {true, false}) {
        CAPTURE(deliverBeforeRelease);
        SongRig rig({0, 0, 1});
        rig.drag(0, 1);
        rig.mouse.press(rig.middleOf(1));
        rig.mouse.dragTo(rig.middleOf(2));
        rig.app.workspace.undo();
        if (deliverBeforeRelease)
            rig.deliverChanges();
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(rig.order() == "00 00 01");
        CHECK(rig.boxesInView() == "00 00 01");
        CHECK(rig.app.editor.canRedo());
    }
}

TEST_CASE("a drag does nothing when undo swapped two equal columns and nothing on screen tells the strip")
{
    const auto identities = [](const SongRig& rig) {
        std::vector<Identity> places;
        for (const auto& place : rig.app.editor.song().order)
            places.push_back(place.identity);
        return places;
    };
    SongRig rig({0, 0, 1});
    const auto original = identities(rig);
    rig.drag(0, 1);
    const auto swapped = identities(rig);
    REQUIRE(swapped != original);
    rig.tap(2); // The page stays on this column, so only the check on release can stop the drag.
    rig.mouse.press(rig.middleOf(0));
    rig.mouse.dragTo(rig.middleOf(2));
    rig.app.workspace.undo();
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(identities(rig) == original);
    rig.redo();
    CHECK(identities(rig) == swapped);
}

TEST_CASE("a tap for a group that ends on a song that has just changed does not count")
{
    SongRig rig({0, 1, 2});
    auto& group = test::find(rig.area, "Group");
    rig.tap(2);
    rig.press("New");
    rig.press("Group");

    SUBCASE("the first one")
    {
        rig.mouse.press(rig.middleOf(3));
        rig.app.workspace.undo();
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(group.getButtonText().contains("first"));
    }
    SUBCASE("the last one")
    {
        rig.tap(OrderSlot{1, 0}); // Any slot stands for its column.
        rig.mouse.press(rig.middleOf(3));
        rig.app.workspace.undo();
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(group.getButtonText().contains("last"));
        rig.tap(OrderSlot{2, 3});
        CHECK(group.getButtonText() == "GROUP 2-3");
    }
}

// The strip hears about a change a moment after it was made.
TEST_CASE("a gesture that ends on a song that has just changed does nothing")
{
    SongRig rig({0, 1, 2});
    rig.tap(OrderSlot{2, 0});
    rig.press("New");
    REQUIRE(rig.order() == "00 01 02 03");

    SUBCASE("a tap")
    {
        rig.mouse.press(rig.middleOf(3));
        rig.app.workspace.undo();
        rig.mouse.release();
    }
    SUBCASE("a tap that also began too late")
    {
        const auto last = rig.middleOf(3);
        rig.app.workspace.undo();
        rig.mouse.press(last);
        rig.mouse.release();
    }
    SUBCASE("a drag of a column")
    {
        const auto first = rig.middleOf(0);
        rig.mouse.press(rig.middleOf(1));
        rig.mouse.dragTo(first);
        rig.app.workspace.undo();
        rig.mouse.release();
    }
    SUBCASE("a drag of a pattern")
    {
        const auto free = rig.middleOf(OrderSlot{0, 2});
        rig.mouse.press(rig.middleOf(OrderSlot{1, 0}));
        rig.mouse.dragTo(free);
        rig.app.workspace.undo();
        rig.mouse.release();
    }
    SUBCASE("a press by a screen reader")
    {
        auto* last = rig.columnInView(3);
        rig.app.workspace.undo();
        last->number.onAccessiblePress(3);
        last->slots[0].onAccessiblePress({3, 0});
    }
    rig.deliverChanges();
    CHECK(rig.order() == "00 01 02");
    CHECK(rig.boxesInView() == "00 01 02");
    CHECK(rig.shown() == 2);
}

TEST_CASE("a screen reader selects a pattern and a whole column")
{
    SongRig rig(threeColumns);
    const auto press = [](juce::Component& box) {
        REQUIRE(box.createAccessibilityHandler()->getActions().invoke(juce::AccessibilityActionType::press));
    };
    press(rig.columnInView(1)->slots[2]);
    CHECK(rig.selected() == "2:3");
    press(rig.columnInView(2)->number);
    CHECK(rig.selected() == "3");
}

TEST_CASE("a finger holds something for a moment to pick it up")
{
    SongRig rig({0, 1, 2, 3});
    rig.strip.isFinger = [](const juce::MouseEvent&) { return true; };

    SUBCASE("a swipe moves nothing and chooses nothing")
    {
        rig.mouse.press(rig.middleOf(1));
        rig.mouse.dragTo(rig.middleOf(3));
        rig.mouse.hold(1000);
        rig.mouse.release();
        CHECK(rig.order() == "00 01 02 03");
        CHECK(rig.selected() == "1");
    }
    SUBCASE("neither does a swipe that begins on an empty slot")
    {
        rig.mouse.press(rig.middleOf(OrderSlot{1, 2}));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 2}));
        rig.mouse.release();
        CHECK(rig.selected() == "1");
    }
    SUBCASE("a column that was held can be dragged")
    {
        rig.mouse.press(rig.middleOf(1));
        rig.mouse.hold(320);
        CHECK(rig.boxesInView() == "00 __/__/__/__ 02 03");
        rig.mouse.dragTo(rig.middleOf(3));
        rig.mouse.release();
        CHECK(rig.order() == "00 02 03 01");
    }
    SUBCASE("a pattern that was held can be dragged")
    {
        rig.mouse.press(rig.middleOf(OrderSlot{1, 0}));
        rig.mouse.hold(320);
        CHECK(rig.boxesInView() == "00 __ 02 03");
        rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 1}));
        rig.mouse.release();
        CHECK(rig.order() == "00 02 03/01");
    }
    SUBCASE("a slow tap is still a tap")
    {
        rig.mouse.press(rig.middleOf(1));
        rig.mouse.hold(1000);
        rig.mouse.release();
        CHECK(rig.order() == "00 01 02 03");
        CHECK(rig.selected() == "2");
    }
}

TEST_CASE("a long song makes only the columns that are in view")
{
    SongRig rig(longSong(mostOrderEntries));
    CHECK(boxesMade(rig.area) <= 21); // Eighteen, two that can be in part, and the one for dragging.
    CHECK(rig.columnInView(0) != nullptr);
    CHECK(rig.columnInView(100) == nullptr);
}

TEST_CASE("a long song needs the colours of only the patterns that are in view")
{
    SongRig rig;
    std::set<PatternId> asked;
    rig.strip.gradientOf = [&asked](PatternId pattern) {
        asked.insert(pattern);
        return juce::Image{};
    };
    rig.open(test::songPlaying(longSong(mostOrderEntries))); // Each of its patterns is another one.
    const auto inView = asked;
    CHECK(inView.size() >= 19);
    CHECK(inView.size() <= 20);
    CHECK_FALSE(inView.contains(test::numbered(100)));

    rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "sustain", 0.0));
    rig.deliverChanges();
    asked.clear(); // Only what the chips need when the control rests counts.
    waitUntil(rig, [&] { return asked.size() >= inView.size(); });
    CHECK(asked == inView);
}

TEST_CASE("18 whole columns are in view, and the arrows scroll the strip and are greyed out at the ends")
{
    SongRig rig(longSong(60));
    CHECK(rig.strip.isInView(17));
    CHECK_FALSE(rig.strip.isInView(18));
    CHECK(rig.isGreyedOut("Scroll back"));
    rig.press("Scroll forward");
    CHECK_FALSE(rig.strip.isInView(0));
    CHECK(rig.strip.isInView(17)); // One column stays in view.
    CHECK_FALSE(rig.isGreyedOut("Scroll back"));
    rig.press("Scroll forward");
    rig.press("Scroll forward");
    CHECK(rig.strip.isInView(59));
    CHECK(rig.isGreyedOut("Scroll forward"));

    SongRig shortSong({0, 1});
    CHECK(shortSong.isGreyedOut("Scroll back"));
    CHECK(shortSong.isGreyedOut("Scroll forward"));
}

TEST_CASE("a new column past the visible part comes into view")
{
    SongRig rig(longSong(18));
    rig.tap(17);
    rig.press("Repeat");
    CHECK(rig.shown() == 18);
    CHECK(rig.strip.isInView(18));
}

TEST_CASE("the tooltip says what a place is, and warns when an edit would change other places too")
{
    SongRig rig({{0, 1}, {0}});
    const auto tooltipAt = [&](int place, std::optional<int> row) {
        const int y = row ? songs::NumberBox::height + *row * songs::SlotBox::height + 5 : 5;
        return rig.strip.tooltipAt({place * songs::ColumnBox::width + 5, y});
    };
    CHECK(tooltipAt(0, std::nullopt) ==
          "Column 1. Tap to select all its patterns. Drag to move the column, or with the middle button to clone it. "
          "Drag with the right button to the right to repeat it, or to the left to select a group.");
    CHECK(tooltipAt(0, 1) == "Column 1, row B, tracks 5 to 8, pattern 1B. Tap to select it. Drag to move it, with "
                             "Ctrl or the middle button to clone it. Press Shift during the drag to repeat it. "
                             "Shift-drag to draw a box. Right-click to repeat the selection here. "
                             "If the selection is empty, this pattern repeats there. "
                             "Right-drag to repeat this pattern in another slot.");
    CHECK(tooltipAt(1, 0).contains("plays in 2 places. An edit changes them all."));
    CHECK(tooltipAt(1, 1).contains("No pattern plays here."));
    CHECK(tooltipAt(1, 1).contains("Right-click to repeat the selection here."));
    CHECK(tooltipAt(2, 0).isEmpty());
    rig.app.workspace.setDragAction(DragAction::copy);
    CHECK(tooltipAt(0, 1).contains("Drag to clone it. Press Shift during the drag to repeat it. "
                                   "Shift-drag to draw a box."));
}

TEST_CASE("a control put back just before its rest is not shown from the turn before")
{
    Song song = test::songPlaying({0, 1});
    song.instruments.front().controls = {{"sustain", 0.0}, {"decay", 300.0}};
    SongRig rig(song);
    const auto chip = [&] { return rig.slotInView({1, 0}).fill; };
    const auto first = chip();
    REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "decay", 9000.0)));
    rig.deliverChanges();
    REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "decay", 300.0)));
    // Do not deliver that last change yet: the rest timer sees the editor's current snapshot.
    for (int wait = 0; wait < 20; ++wait)
        rig.waitForTimers(20);
    CHECK(looksLike(chip(), first));
    rig.deliverChanges();

    rig.app.workspace.change(setSlot(1, {0, 1}, Note{.pitch = Pitch{100}}));
    rig.deliverChanges();
    SongRig fresh(rig.app.editor.song());
    CHECK(looksLike(chip(), fresh.slotInView({1, 0}).fill));
}

namespace {
std::vector<juce::FillType> chipsOf(SongRig& rig, int columns)
{
    std::vector<juce::FillType> all;
    for (int place = 0; place < columns; ++place)
        for (int row = 0; row < rowCount; ++row)
            all.push_back(rig.slotInView({place, row}).fill);
    return all;
}

// How many chips have changed. They must be the first ones.
int changedSince(const std::vector<juce::FillType>& before, const std::vector<juce::FillType>& now)
{
    std::ptrdiff_t changed = 0;
    for (size_t i = 0; i < before.size(); ++i)
        changed += now[i] != before[i];
    CHECK(std::equal(before.begin() + changed, before.end(), now.begin() + changed));
    return static_cast<int>(changed);
}
} // namespace

TEST_CASE("chips wait in portions while the playhead moves and a click counts, and the timer stops")
{
    ChipClock clock{10.0}; // One chip in each portion.
    SongRig rig(chipSong(6));
    const auto fill = [&](OrderSlot slot) { return rig.slotInView(slot).fill; };
    const auto old = fill({5, 3});
    const auto before = chipsOf(rig, 6);
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "decay", 9000.0)));
    rig.deliverChanges();

    REQUIRE(nextPortion());
    CHECK(changedSince(before, chipsOf(rig, 6)) == chipClockCalls / 2); // Asked at its start and after its one chip
    CHECK(fill({5, 3}) == old);

    const auto playhead = rig.app.workspace.playhead();
    rig.runSteps(1);
    CHECK(rig.app.workspace.playhead() != playhead);
    rig.tap(OrderSlot{2, 1});
    CHECK(rig.selected() == "3:2");
    CHECK(fill({5, 3}) == old); // Still waiting while the click counted.

    for (int portion = 1; portion < 6 * rowCount && fill({5, 3}) == old; ++portion)
        REQUIRE(nextPortion());
    CHECK(fill({5, 3}) != old); // The last one
    CHECK_FALSE(nextPortion(200));

    SongRig fresh(rig.app.editor.song());
    for (int place = 0; place < 6; ++place)
        for (int row = 0; row < rowCount; ++row)
            CHECK(looksLike(fill({place, row}), fresh.slotInView({place, row}).fill));
}

TEST_CASE("a portion of the chips ends before one that does not fit any more, but has at least one")
{
    struct Portion {
        double millisecondsEach;
        int chips;
    };
    constexpr Portion onHostedWindows{2.6, 3}; // So that a full song follows in about half a second there.
    for (const auto& [each, chips] :
         {Portion{1.0, 8}, {2.0, 4}, onHostedWindows, {3.0, 2}, {4.0, 2}, {5.0, 1}, {50.0, 1}}) {
        CAPTURE(each);
        ChipClock clock{each};
        SongRig rig(chipSong(18));
        const auto before = chipsOf(rig, 18);
        REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "decay", 9000.0)));
        rig.deliverChanges();
        REQUIRE(nextPortion());
        const int portions = chipClockCalls / (1 + chips);
        CHECK(chipClockCalls == portions * (1 + chips));
        CHECK(changedSince(before, chipsOf(rig, 18)) == portions * chips);
    }
}

TEST_CASE("the strip names the patterns in view from left to right and from the top row down")
{
    SongRig rig(chipSong(24));
    const auto canonical = [&] {
        const auto listed = rig.strip.patternsInView();
        std::vector<PatternId> inOrder;
        for (const auto& column : rig.app.editor.song().order)
            for (const auto& id : column.patterns)
                if (id && std::ranges::find(listed, *id) != listed.end())
                    inOrder.push_back(*id);
        CHECK(listed == inOrder);
        return listed;
    };
    const auto first = canonical();
    CHECK(first.size() >= 19 * rowCount); // At least the 18 whole columns and a cut one.
    CHECK(std::ranges::find(first, test::numbered(0)) != first.end());
    rig.strip.turnPage(1);
    const auto second = canonical();
    CHECK(second != first);
    CHECK(std::ranges::find(second, test::numbered(0)) == second.end());
    CHECK(std::ranges::find(second, test::numbered(23 * rowCount)) != second.end());
}

TEST_CASE("a strip scrolled while chips wait ends with every chip fresh and nothing waiting")
{
    ChipClock clock{3.0}; // Two chips in each portion.
    SongRig rig(chipSong(24));
    const auto fill = [&](OrderSlot slot) { return rig.slotInView(slot).fill; };
    const auto old = fill({12, 2});
    REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "decay", 9000.0)));
    rig.deliverChanges();
    while (chipClockCalls < 5 * (1 + 2)) // Five portions, or a few more
        REQUIRE(nextPortion());
    CHECK(fill({12, 2}) == old);
    rig.strip.turnPage(1);
    int portions = 0;
    while (portions < 100 && nextPortion(200))
        ++portions;
    CHECK(portions < 100);
    SongRig fresh(rig.app.editor.song());
    fresh.strip.turnPage(1);
    for (int place = 0; place < 24; ++place) {
        if (!rig.columnInView(place) || !fresh.columnInView(place))
            continue;
        for (int row = 0; row < rowCount; ++row)
            CHECK(looksLike(fill({place, row}), fresh.slotInView({place, row}).fill));
    }
    CHECK(fill({12, 2}) != old);
}

TEST_CASE("the strip stays where it was scrolled when the chosen column gets another number while its chips wait")
{
    ChipClock clock{3.0}; // Two chips in each portion.
    SongRig rig(chipSong(40));
    auto& view = test::find<juce::Viewport>(rig.strip, "");
    constexpr int chosen = 30, position = 5;
    view.setViewPosition(40 * songs::ColumnBox::width, 0);
    rig.tap(OrderSlot{chosen, 0});
    view.setViewPosition(0, 0);
    rig.selectGroup(1, 2);
    view.setViewPosition(position, 0);
    const auto old = rig.slotInView({12, 2}).fill;
    REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "decay", 9000.0)));
    rig.deliverChanges();
    REQUIRE(nextPortion());
    REQUIRE(rig.slotInView({12, 2}).fill == old);

    rig.press("Delete");
    CHECK(rig.shown() == chosen - 2);
    CHECK(view.getViewPositionX() == position);
    int portions = 0;
    for (; portions < 100 && nextPortion(200); ++portions)
        CHECK(view.getViewPositionX() == position);
    CHECK(portions < 100);

    SongRig fresh(rig.app.editor.song());
    test::find<juce::Viewport>(fresh.strip, "").setViewPosition(position, 0);
    for (int place = 0; place < 18; ++place)
        for (int row = 0; row < rowCount; ++row)
            CHECK(looksLike(rig.slotInView({place, row}).fill, fresh.slotInView({place, row}).fill));
}

TEST_CASE("nothing happens after the page is closed while its chips wait")
{
    ChipClock clock{10.0};
    test::Rig rig;
    REQUIRE(rig.app.workspace.openSong(chipSong(6)).ok());
    auto page = std::make_unique<PageView>(rig.model);
    rig.deliverChanges();
    REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "decay", 9000.0)));
    rig.deliverChanges();
    REQUIRE(nextPortion());
    page.reset();
    CHECK_FALSE(nextPortion(200));
}
