// The middle and the right button, Ctrl and the second press in the song, for one pattern at a time.

#include "../DoubleClickTime.h"
#include "../Messages.h"
#include "../HiddenWindow.h"
#include "SongRig.h"
#include "grid/GridKeys.h"
#include "mixer/MixerButton.h"
#include "mixer/MixerPanel.h"
#include "shell/LargePanel.h"

#include "core/edit/SongCommands.h"

using namespace iconsequence;
using juce::KeyPress;
using test::ColumnNumbers;
using test::SongRig;
using Columns = std::vector<ColumnNumbers>;
using Mods = juce::ModifierKeys;

namespace {
constexpr int left = Mods::leftButtonModifier, middle = Mods::middleButtonModifier, right = Mods::rightButtonModifier;
constexpr int withCtrl = left | Mods::ctrlModifier;
#if JUCE_MAC
constexpr int cloneClicks[]{middle, withCtrl};
#else
constexpr int cloneClicks[]{middle};
#endif
constexpr int none = -1;

// What is going on while the mouse does something.
struct Situation {
    const char* name;
    bool plays;
    bool loops;
    bool hasGroup;
};
constexpr Situation stopped{"stopped", false, false, false};
constexpr Situation situations[]{stopped,
                                 {"with Loop, stopped", false, true, false},
                                 {"with a group, stopped", false, false, true},
                                 {"playing", true, false, false},
                                 {"playing, with Loop", true, true, false},
                                 {"playing, with Loop and a group", true, true, true}};

int& at(Columns& columns, OrderSlot slot)
{
    if (slot.place == std::ssize(columns))
        columns.push_back(ColumnNumbers(rowCount, none));
    return columns.at(static_cast<std::size_t>(slot.place)).at(static_cast<std::size_t>(slot.row));
}

std::string textOf(const Columns& columns)
{
    return test::orderAsText(test::songWithColumns(columns));
}

// The pattern 5 with the frame in the middle column, and a full column on either side, but for the slots of one row.
// Neither is empty, so a pattern can go there and leave again.
Columns songWithRoomIn(int row)
{
    Columns columns{{0, 1, 2, 3}, ColumnNumbers(rowCount, none), {6, 7, 8, 9}};
    at(columns, {0, row}) = at(columns, {2, row}) = none;
    at(columns, {1, 1}) = 5;
    at(columns, {1, 2}) = 4;
    return columns;
}
constexpr OrderSlot framed{1, 1};

template <typename Kind>
Kind* firstIn(juce::Component& parent)
{
    for (auto* child : parent.getChildren()) {
        if (auto* match = dynamic_cast<Kind*>(child))
            return match;
        if (auto* deeper = firstIn<Kind>(*child))
            return deeper;
    }
    return nullptr;
}

struct MouseRig : SongRig {
    // Nobody listens here. With fewer frames in a second, the same steps are played in a quarter of the time.
    static constexpr int fewer = 4;
    static constexpr int framesPerStep = SongRig::framesPerStep / fewer;
    void runSteps(int steps) { run(steps * framesPerStep); }

    explicit MouseRig(const Columns& columns, const Situation& situation = stopped) : SongRig(columns)
    {
        app.engine.prepare(sampleRate / fewer, 480);
        CHECK(app.workspace.dragAction() == DragAction::move);
        tap(framed);
        if (situation.hasGroup)
            selectGroup(0, 1);
        app.workspace.setLooping(situation.loops);
        if (situation.plays) {
            app.workspace.togglePlay();
            run(5 * framesPerStep + framesPerStep / 2);
        }
        deliverChanges();
    }
    ~MouseRig() { app.workspace.removeListener(&ear); }

    void click(int button, juce::Point<float> point, int millisecondsLater = 1000)
    {
        mouse.held = Mods{button};
        mouse.press(point, millisecondsLater);
        mouse.release();
        mouse.held = Mods{left};
        deliverChanges();
    }
    void rightClick(OrderSlot slot, int millisecondsLater = 1000) { click(right, middleOf(slot), millisecondsLater); }

    void penClickAt(juce::Point<float> point, int millisecondsLater = 1000)
    {
        const juce::ScopedValueSetter pen{mouse.source, test::penSource().value()};
        click(right, point, millisecondsLater);
    }
    void penClick(OrderSlot slot, int millisecondsLater = 1000) { penClickAt(middleOf(slot), millisecondsLater); }

    void pressHolding(int keysAndButtons, OrderSlot slot)
    {
        mouse.held = Mods{keysAndButtons};
        mouse.press(middleOf(slot));
    }
    void dragHolding(int keysAndButtons, OrderSlot from, juce::Point<float> to)
    {
        pressHolding(keysAndButtons, from);
        mouse.dragTo(to);
        mouse.release();
        mouse.held = Mods{left};
        deliverChanges();
    }
    void dragHolding(int keysAndButtons, OrderSlot from, OrderSlot to)
    {
        dragHolding(keysAndButtons, from, middleOf(to));
    }
    void clickPressAndDrag(OrderSlot from, juce::Point<float> to)
    {
        click(left, middleOf(from));
        mouse.press(middleOf(from), 200);
        mouse.dragTo(to);
        mouse.release();
        deliverChanges();
    }

    // So many units from the left edge of a slot, at half its height. A slot is 39 wide.
    juce::Point<float> inSlot(OrderSlot slot, float units)
    {
        const auto middleOfWidth = static_cast<float>(songs::SlotBox::width) * 0.5f;
        return middleOf(slot).translated(units - middleOfWidth, 0);
    }
    // Where the column at this place begins.
    juce::Point<float> between(int place, int row) { return inSlot({place, row}, 0); }

    // Where the strip shows that a copy would land, or what moves. Empty when it would not.
    std::optional<songs::DropTarget> marked(bool alsoMoves = false)
    {
        const auto* mark = firstIn<songs::DropMark>(strip);
        REQUIRE(mark != nullptr);
        return mark->isVisible() && (alsoMoves || mark->copies()) ? std::optional(mark->target()) : std::nullopt;
    }

    Pattern patternAt(OrderSlot slot) const
    {
        const Song& song = app.editor.song();
        return *song.findPattern(*song.order.at(static_cast<std::size_t>(slot.place)).at(slot.row));
    }
    juce::String deleteSays() { return test::find(area, "Delete").getButtonText(); }
    songs::SlotFace lifted()
    {
        const songs::SlotBox* found = nullptr;
        for (auto* child : strip.getChildren())
            for (auto* columns : child->getChildren())
                for (auto* holder : columns->getChildren())
                    for (auto* box : holder->getChildren())
                        if (auto* slot = dynamic_cast<songs::SlotBox*>(box); slot && slot->isAlwaysOnTop())
                            found = slot;
        REQUIRE(found != nullptr);
        REQUIRE(found->isVisible());
        return found->face();
    }

    struct Said final : Workspace::Listener {
        void messageToShow(const juce::String& text) override { last = text; }
        juce::String last;
    };
    Said ear;
    bool isListening = (app.workspace.addListener(&ear), true);
};

// The song in the whole page, in a window that JUCE takes for a real one.
struct PageRig : SongRig {
    explicit PageRig(const Columns& columns) : SongRig(columns)
    {
        window.setWantsKeyboardFocus(true); // As the real one does.
        deliverAll();
    }

    void click(juce::Component& part, juce::Point<float> point)
    {
        window.clickAt(part, point, time += 2000);
        deliverAll();
    }
    void click(int button, OrderSlot slot)
    {
        window.button = Mods{button};
        click(stripOnPage, test::pointInStrip(slot));
        window.button = Mods{left};
    }
    // Lets go where it has come to, with this key pressed just before.
    void drag(int keysAndButtons, OrderSlot from, OrderSlot to, std::optional<int> keyAtTheEnd = {})
    {
        window.button = Mods{keysAndButtons};
        window.pressAt(stripOnPage, test::pointInStrip(from), time += 2000);
        window.dragTo(stripOnPage, test::pointInStrip(to), time += 50);
        if (keyAtTheEnd)
            type(*keyAtTheEnd);
        window.releaseAt(stripOnPage, test::pointInStrip(to), time += 50);
        window.button = Mods{left};
        deliverAll();
    }
    void type(int key)
    {
        window.getPeer()->handleKeyPress(KeyPress{key});
        window.getPeer()->handleKeyUpOrDown(false);
        deliverAll();
    }
    void deliverAll()
    {
        test::deliverMessages();
        deliverChanges();
    }

    PageView page{model};
    test::HiddenWindow window{page};
    songs::SongStrip& stripOnPage = test::find<songs::SongStrip>(page, "Song");
    juce::int64 time = 10000;
};

// What holds for everything that the mouse does here: it is one step to undo, Undo gives back the very song from
// before and Redo the one from after, and the music goes on where it was.
// A group stays as it is, unless the test says what becomes of it.
template <typename Gesture>
void checkGesture(const Columns& columns, const Situation& situation, const Columns& expected,
                  const std::string& selectedAfter, const Gesture& gesture,
                  std::optional<PlaceRange> groupAfter = std::nullopt)
{
    CAPTURE(std::string{situation.name});
    MouseRig rig(columns, situation);
    const auto before = rig.app.editor.snapshot();
    if (!groupAfter)
        groupAfter = rig.app.workspace.group();
    const auto heardBefore = rig.app.workspace.playhead();
    const auto columnHeard = identityAt(before->order, heardBefore.place);

    gesture(rig);
    CHECK(rig.order() == textOf(expected));
    CHECK(rig.boxesInView() == rig.order());
    CHECK(rig.selected() == selectedAfter);
    CHECK(rig.selectedInView() == selectedAfter);
    CHECK(rig.app.workspace.group() == groupAfter);

    if (situation.plays) {
        rig.runSteps(3);
        const auto heardNow = rig.app.workspace.playhead();
        CHECK(heardNow.step == heardBefore.step + 3);
        CHECK(identityAt(rig.app.editor.song().order, heardNow.place) == columnHeard);
        if (situation.loops && !situation.hasGroup) {
            rig.runSteps(stepCount - heardNow.step); // Until the column has begun again.
            const auto next = rig.app.workspace.playhead();
            CHECK(next.step == 0);
            CHECK(identityAt(rig.app.editor.song().order, next.place) == columnHeard);
        }
        rig.app.workspace.togglePlay();
    }
    const auto after = rig.app.editor.snapshot();
    rig.undo();
    CHECK(rig.app.editor.song() == *before);
    CHECK(haveSameIdentities(rig.app.editor.song(), *before));
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.redo();
    CHECK(rig.app.editor.song() == *after);
    CHECK(haveSameIdentities(rig.app.editor.song(), *after));
}

template <typename Check>
void inEachRowAndSituation(const Check& check)
{
    for (int row = 0; row < rowCount; ++row)
        for (const auto& situation : situations) {
            CAPTURE(row);
            check(row, situation);
        }
}

// What the next copy is called. In these songs each pattern has a note, so a number is only free when nobody has it.
int lowestFree(const Columns& columns)
{
    int number = 0;
    while (std::ranges::any_of(columns, [&](const auto& rows) { return std::ranges::count(rows, number) > 0; }))
        ++number;
    return number;
}
} // namespace

TEST_CASE("a right click on an empty slot puts a copy of the pattern with the frame there and selects the copy")
{
    inEachRowAndSituation([](int row, const Situation& situation) {
        const auto columns = songWithRoomIn(row);
        for (const OrderSlot empty : {OrderSlot{0, row}, {2, row}, {3, row}}) {
            CAPTURE(empty.place);
            auto expected = columns;
            at(expected, empty) = at(expected, framed);
            const auto selected = std::to_string(empty.place + 1) + ':' + std::to_string(row + 1);
            checkGesture(columns, situation, expected, selected, [&](MouseRig& rig) {
                const auto original = rig.patternAt(framed);
                rig.rightClick(empty);
                CHECK(rig.patternAt(empty).slots == original.slots);
                CHECK(rig.patternAt(empty).identity == original.identity);
            });
        }
    });
}

TEST_CASE("clone clicks copy patterns on release and edits stay with the clone")
{
    for (const int button : cloneClicks)
        for (const bool reverse : {false, true}) {
            MouseRig rig(songWithRoomIn(3));
            const OrderSlot target{0, reverse ? 3 : 1};
            if (reverse)
                rig.tap(target);
            const auto before = rig.app.editor.snapshot();
            const auto original = rig.patternAt(framed);
            rig.pressHolding(button, reverse ? framed : target);
            CHECK(rig.app.editor.snapshot() == before);
            rig.mouse.release();
            rig.deliverChanges();
            REQUIRE(rig.app.editor.song().order[0].at(target.row));
            CHECK(rig.patternAt(target).identity != original.identity);
            CHECK(rig.patternAt(target).slots == original.slots);
            rig.app.workspace.enterNote(Pitch{100});
            rig.deliverChanges();
            CHECK(rig.patternAt(target).slots != original.slots);
            CHECK(rig.patternAt(framed).slots == original.slots);
            rig.undo();
            rig.undo();
            CHECK(rig.app.editor.song() == *before);
            CHECK(haveSameIdentities(rig.app.editor.song(), *before));
        }
}

TEST_CASE("clone clicks can turn a linked repeat into an independent pattern")
{
    for (const int button : cloneClicks) {
        MouseRig rig(Columns{{0, 5}, {4, 5}, {8}});
        const OrderSlot target{0, 1};
        const auto before = rig.app.editor.snapshot();
        rig.click(button, rig.middleOf(target));
        REQUIRE(rig.app.editor.song().order[0].at(1));
        CHECK(rig.patternAt(target).identity != rig.patternAt(framed).identity);
        CHECK(rig.patternAt(target).slots == rig.patternAt(framed).slots);
        rig.undo();
        CHECK(rig.app.editor.song() == *before);
    }
}

TEST_CASE("editing a right-click repeat changes its source and the next repeat")
{
    MouseRig rig(songWithRoomIn(3));
    const OrderSlot first{0, 3}, second{2, 3};
    const SlotPosition noteOnScreen{3 * tracksInPattern, 0};
    const auto before = rig.app.editor.snapshot();
    const auto original = rig.patternAt(framed);

    rig.rightClick(first);
    REQUIRE(rig.selectedInView() == "1:4");
    CHECK(rig.app.workspace.shownSlot(noteOnScreen) == original.at({0, 0}));
    const auto firstCopy = rig.app.editor.snapshot();

    rig.app.workspace.enterNote(Pitch{100});
    rig.deliverChanges();
    const auto edited = rig.patternAt(first);
    REQUIRE(edited.slots != original.slots);
    CHECK(rig.patternAt(framed).slots == edited.slots);
    const auto afterEdit = rig.app.editor.snapshot();

    rig.rightClick(second);
    CHECK(rig.selectedInView() == "3:4");
    CHECK(rig.patternAt(second).identity == edited.identity);
    CHECK(rig.patternAt(second).slots == edited.slots);
    CHECK(rig.app.workspace.shownSlot(noteOnScreen) == edited.at({0, 0}));
    const auto both = rig.app.editor.snapshot();

    for (const auto& expected : {afterEdit, firstCopy, before}) {
        rig.undo();
        CHECK(rig.app.editor.song() == *expected);
        CHECK(haveSameIdentities(rig.app.editor.song(), *expected));
    }
    CHECK_FALSE(rig.app.editor.canUndo());
    for (const auto& expected : {firstCopy, afterEdit, both}) {
        rig.redo();
        CHECK(rig.app.editor.song() == *expected);
        CHECK(haveSameIdentities(rig.app.editor.song(), *expected));
    }
}

TEST_CASE("arranger right click shows a copy without scrolling or taking playback out of its loop")
{
    for (const bool hasGroup : {false, true}) {
        CAPTURE(hasGroup);
        MouseRig rig(Columns{{0}, {4, 5}, {8}, {9}, {10}}, {"playing with Loop", true, true, hasGroup});
        constexpr int labelsWidth = 23;
        rig.strip.setSize(labelsWidth + 15 * songs::ColumnBox::width / 4, rig.strip.getHeight());
        const OrderSlot first{3, 2}, second{2, 2};
        REQUIRE(rig.strip.isInView(framed.place));
        REQUIRE_FALSE(rig.strip.isInView(first.place));
        REQUIRE(rig.numberInView(framed.place).playedSoFar);
        const auto before = rig.app.editor.snapshot();

        rig.rightClick(first);
        CHECK(rig.selectedInView() == "4:3");
        CHECK(rig.app.workspace.shownSlot({2 * tracksInPattern, 0}) == rig.patternAt(first).at({0, 0}));
        CHECK(rig.strip.isInView(framed.place));
        const auto firstCopy = rig.app.editor.snapshot();

        rig.rightClick(second);
        CHECK(rig.selectedInView() == "3:3");
        rig.runSteps(stepCount);
        const int playingPlace = hasGroup ? 0 : framed.place;
        CHECK(rig.app.workspace.playhead().place == playingPlace);
        CHECK(rig.strip.isInView(playingPlace));
        CHECK(rig.numberInView(playingPlace).playedSoFar);
        CHECK(rig.selectedInView() == "3:3");

        for (const auto& expected : {firstCopy, before}) {
            rig.undo();
            CHECK(rig.app.editor.song() == *expected);
            CHECK(haveSameIdentities(rig.app.editor.song(), *expected));
        }
        CHECK_FALSE(rig.app.editor.canUndo());
        rig.runSteps(hasGroup ? 2 * stepCount : stepCount);
        CHECK(rig.app.workspace.playhead().place == playingPlace);
        CHECK(rig.strip.isInView(playingPlace));

        rig.tap(OrderSlot{2, 0});
        rig.runSteps(stepCount + 1);
        CHECK(rig.selectedInView() == "3:1");
        CHECK(rig.app.workspace.playhead().place == 2);
        CHECK(rig.app.workspace.loopedPlaces() == PlaceRange{2, 2});
    }
}

TEST_CASE("a tap that the sequencer refuses leaves the playing section looping")
{
    MouseRig rig(Columns{{0}, {1, none}, {2}});
    Song song = rig.app.editor.song();
    song.findPattern(test::numbered(1))->at({tracksInPattern - 1, 6}) = PatternBreak{};
    rig.open(song);
    rig.tap(OrderSlot{0, 0});
    rig.app.workspace.setLooping(true);
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    rig.rightClick(OrderSlot{1, 1});
    REQUIRE(rig.selectedInView() == "2:2");
    REQUIRE(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
    rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
    rig.app.workspace.tapSlot({0, 8});
    rig.deliverChanges();
    rig.runSteps(stepCount + 1);
    CHECK(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
    CHECK(rig.app.workspace.playhead().place == 0);
}

TEST_CASE("a tap that the sequencer accepts moves the loop to the shown column")
{
    MouseRig rig(Columns{{0}, {1, none}, {2}});
    rig.tap(OrderSlot{0, 0});
    rig.app.workspace.setLooping(true);
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    rig.rightClick(OrderSlot{1, 1});
    REQUIRE(rig.selectedInView() == "2:2");
    REQUIRE(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
    rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
    rig.app.workspace.tapSlot({0, 8});
    rig.deliverChanges();
    rig.runSteps(stepCount + 1);
    CHECK(rig.app.workspace.loopedPlaces() == PlaceRange{1, 1});
    CHECK(rig.app.workspace.playhead().place == 1);
}

TEST_CASE("copy dragging into the shown column keeps the playing section looping")
{
    MouseRig rig(Columns{{0}, {1, none, none}, {2}});
    rig.tap(OrderSlot{0, 0});
    rig.app.workspace.setLooping(true);
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    rig.rightClick(OrderSlot{1, 2});
    REQUIRE(rig.selectedInView() == "2:3");
    REQUIRE(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
    rig.dragHolding(withCtrl, OrderSlot{0, 0}, OrderSlot{1, 1});
    CHECK(rig.selectedInView() == "2:2");
    CHECK(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
    rig.runSteps(stepCount + 1);
    CHECK(rig.app.workspace.playhead().place == 0);
}

TEST_CASE("stopping brings the selected copy into view")
{
    MouseRig rig(Columns{{0}, {4}, {8}, {9}, {10}});
    constexpr int labelsWidth = 23;
    rig.strip.setSize(labelsWidth + 15 * songs::ColumnBox::width / 4, rig.strip.getHeight());
    rig.tap(OrderSlot{0, 0});
    rig.app.workspace.setLooping(true);
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    rig.rightClick(OrderSlot{3, 1});
    REQUIRE(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
    REQUIRE(rig.strip.isInView(0));
    REQUIRE_FALSE(rig.strip.isInView(3));
    REQUIRE(rig.selected() == "4:2");
    rig.app.workspace.togglePlay();
    rig.deliverChanges();
    CHECK(rig.strip.isInView(3));
    CHECK(rig.selected() == "4:2");
}

TEST_CASE("stopping brings the selected copy into view while a group loops")
{
    MouseRig rig(Columns{{0}, {4, 5}, {8}, {9}, {10}});
    constexpr int labelsWidth = 23;
    rig.strip.setSize(labelsWidth + 15 * songs::ColumnBox::width / 4, rig.strip.getHeight());
    rig.tap(OrderSlot{0, 0});
    rig.selectGroup(0, 1);
    rig.app.workspace.setLooping(true);
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    rig.rightClick(OrderSlot{3, 2});
    REQUIRE(rig.app.workspace.group() == PlaceRange{0, 1});
    REQUIRE(rig.strip.isInView(0));
    REQUIRE_FALSE(rig.strip.isInView(3));
    REQUIRE(rig.selected() == "4:3");
    rig.app.workspace.togglePlay();
    rig.deliverChanges();
    CHECK(rig.strip.isInView(3));
    CHECK(rig.selected() == "4:3");
}

TEST_CASE("stopping leaves a manually scrolled strip alone during a hold")
{
    MouseRig rig(Columns{{0}, {4}, {8}, {9}, {10}, {11}, {12}});
    constexpr int labelsWidth = 23;
    rig.strip.setSize(labelsWidth + 15 * songs::ColumnBox::width / 4, rig.strip.getHeight());
    rig.tap(OrderSlot{0, 0});
    rig.app.workspace.setLooping(true);
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    rig.rightClick(OrderSlot{3, 1});
    REQUIRE(rig.selected() == "4:2");
    REQUIRE(rig.app.workspace.loopedPlaces() == PlaceRange{0, 0});
    rig.strip.turnPage(1);
    rig.strip.turnPage(1);
    rig.deliverChanges();
    REQUIRE_FALSE(rig.strip.isInView(3));
    auto& viewport = test::find<juce::Viewport>(rig.strip, "");
    const int scrolledTo = viewport.getViewPositionX();
    rig.app.workspace.togglePlay();
    rig.deliverChanges();
    CHECK(viewport.getViewPositionX() == scrolledTo);
}

TEST_CASE("stopping leaves a manually scrolled strip alone with Loop off")
{
    MouseRig rig(Columns{{0}, {4}, {8}, {9}, {10}, {11}, {12}});
    constexpr int labelsWidth = 23;
    rig.strip.setSize(labelsWidth + 15 * songs::ColumnBox::width / 4, rig.strip.getHeight());
    rig.tap(OrderSlot{0, 0});
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    rig.strip.turnPage(1);
    rig.strip.turnPage(1);
    rig.deliverChanges();
    auto& viewport = test::find<juce::Viewport>(rig.strip, "");
    const int scrolledTo = viewport.getViewPositionX();
    rig.app.workspace.togglePlay();
    rig.deliverChanges();
    CHECK(viewport.getViewPositionX() == scrolledTo);
}

TEST_CASE("stopping leaves a manually scrolled strip alone with Loop on and no hold")
{
    MouseRig rig(Columns{{0}, {4}, {8}, {9}, {10}, {11}, {12}});
    constexpr int labelsWidth = 23;
    rig.strip.setSize(labelsWidth + 15 * songs::ColumnBox::width / 4, rig.strip.getHeight());
    rig.tap(OrderSlot{0, 0});
    rig.app.workspace.setLooping(true);
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    rig.strip.turnPage(1);
    rig.strip.turnPage(1);
    rig.deliverChanges();
    auto& viewport = test::find<juce::Viewport>(rig.strip, "");
    const int scrolledTo = viewport.getViewPositionX();
    rig.app.workspace.togglePlay();
    rig.deliverChanges();
    CHECK(viewport.getViewPositionX() == scrolledTo);
}

namespace {
// A strip that is narrower than its song, while Loop plays the second column or a group of the first two. The fourth
// column has just got a copy by right click, and its notes are shown.
struct HeldCopyRig : MouseRig {
    static constexpr OrderSlot firstCopy{3, 3};

    explicit HeldCopyRig(bool hasGroup, const Columns& columns = {{0}, {4, 5}, {8}, {9}, {10}, {11}, {12}},
                         const std::function<void(SongRig&)>& editBefore = [](SongRig&) {})
        : MouseRig(columns)
    {
        editBefore(*this);
        tap(framed);
        if (hasGroup)
            selectGroup(0, 1);
        app.workspace.setLooping(true);
        app.workspace.togglePlay();
        runSteps(1);
        looped = app.workspace.loopedPlaces();
        constexpr int labelsWidth = 23;
        strip.setSize(labelsWidth + 15 * songs::ColumnBox::width / 4, strip.getHeight());
        rightClick(firstCopy);
        REQUIRE(selected() == "4:4");
        checkHeld();
    }

    int position() { return test::find<juce::Viewport>(strip, "").getViewPositionX(); }

    // On the part of a slot that is in view. The column has to be cut off.
    void rightClickCutOff(OrderSlot slot)
    {
        REQUIRE_FALSE(strip.isInView(slot.place));
        const bool isCutOnTheLeft = slot.place * songs::ColumnBox::width < position();
        const int units = isCutOnTheLeft ? songs::ColumnBox::width - 5 : 5;
        click(right, inSlot(slot, static_cast<float>(units)));
    }

    void checkHeld()
    {
        CHECK(app.workspace.loopedPlaces() == looped);
        CHECK(app.workspace.keepsPlayingSectionInView());
    }
    void stop()
    {
        checkHeld();
        app.workspace.togglePlay();
        deliverChanges();
        REQUIRE_FALSE(app.workspace.isPlaying());
    }
    void checkStopLeavesTheStrip()
    {
        REQUIRE_FALSE(strip.isInView(shown()));
        const int before = position();
        stop();
        CHECK(position() == before);
    }

    std::optional<PlaceRange> looped;
};
} // namespace

TEST_CASE("stopping shows the latest copy, also when the strip was scrolled by hand before it")
{
    for (const bool hasGroup : {false, true}) {
        CAPTURE(hasGroup);
        HeldCopyRig rig(hasGroup);
        rig.strip.turnPage(1);
        rig.rightClickCutOff({5, 1});
        REQUIRE(rig.selected() == "6:2");
        rig.runSteps(stepCount);
        REQUIRE_FALSE(rig.strip.isInView(5));
        rig.stop();
        CHECK(rig.strip.isInView(5));
        CHECK(rig.selected() == "6:2");
    }
}

TEST_CASE("stopping shows the latest copy, also when it went into the column that was already shown")
{
    for (const bool hasGroup : {false, true}) {
        CAPTURE(hasGroup);
        HeldCopyRig rig(hasGroup);
        rig.strip.turnPage(1);
        rig.strip.turnPage(1);
        rig.rightClickCutOff({3, 1});
        REQUIRE(rig.selected() == "4:2");
        rig.runSteps(stepCount);
        REQUIRE_FALSE(rig.strip.isInView(3));
        rig.stop();
        CHECK(rig.strip.isInView(3));
        CHECK(rig.selected() == "4:2");
    }
}

TEST_CASE("stopping leaves the strip alone when it was scrolled by hand after the latest copy")
{
    for (const bool hasGroup : {false, true}) {
        CAPTURE(hasGroup);
        HeldCopyRig rig(hasGroup);
        rig.strip.turnPage(1);
        rig.rightClickCutOff({5, 1});
        REQUIRE(rig.selected() == "6:2");
        rig.strip.turnPage(-1);
        rig.checkStopLeavesTheStrip();
    }
}

TEST_CASE("stopping leaves a strip scrolled by hand alone after a right click that makes no copy")
{
    const auto check = [](HeldCopyRig& rig, OrderSlot slot, const juce::String& message) {
        rig.strip.turnPage(1);
        rig.strip.turnPage(1);
        rig.ear.last.clear();
        const auto patternsBefore = rig.app.editor.song().patterns.size();
        rig.penClick(slot);
        CHECK(rig.ear.last == message);
        CHECK(rig.app.editor.song().patterns.size() == patternsBefore);
        rig.checkStopLeavesTheStrip();
    };
    for (const bool hasGroup : {false, true}) {
        CAPTURE(hasGroup);
        {
            HeldCopyRig rig(hasGroup);
            REQUIRE(rig.app.workspace.change(removeFromColumn(framed))); // Its source
            rig.deliverChanges();
            rig.penClick(HeldCopyRig::firstCopy); // Takes it out again, so an empty slot is selected.
            check(rig, {5, 1}, "Tap one pattern in the song first.");
        }
        {
            Columns columns;
            for (int number = 0; number < mostPatterns; number += 3)
                columns.push_back({number, (number + 1) % mostPatterns, (number + 2) % mostPatterns});
            HeldCopyRig rig(hasGroup, columns);
            check(rig, {5, 3}, "A song can have 1000 patterns at most.");
        }
        {
            HeldCopyRig rig(hasGroup, {{0}, {4, 5}, {8}, {9}, {10}, {11, 13}, {12}});
            check(rig, {5, 1}, ""); // It takes a pattern out.
            CHECK(rig.order() == "00 04/05 08 09/--/--/05 10 11 12");
        }
    }
}

TEST_CASE("stopping shows a copy that was made right after the wheel, which leaves the strip between two columns")
{
    PageRig rig(Columns(30, {0}));
    auto& viewport = test::find<juce::Viewport>(rig.stripOnPage, "");
    rig.click(left, {5, 0});
    rig.app.workspace.setLooping(true);
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    rig.click(right, {10, 1});
    REQUIRE(rig.selected() == "11:2");

    const juce::MouseWheelDetails notch{
        .deltaX = 0, .deltaY = -60.0f / 256.0f, .isReversed = false, .isSmooth = false, .isInertial = false};
    rig.window.turnWheelAt(rig.stripOnPage, test::pointInStrip({6, 0}), notch, rig.time += 2000);
    const int scrolledTo = viewport.getViewPositionX();
    constexpr OrderSlot second{1, 1};
    const auto rightEdgeOfSecond = test::pointInStrip(second).translated(14.0f - static_cast<float>(scrolledTo), 0);
    rig.window.button = Mods{right};
    rig.click(rig.stripOnPage, rightEdgeOfSecond);
    rig.window.button = Mods{left};
    REQUIRE(rig.selected() == "2:2");
    REQUIRE(viewport.getViewPositionX() == scrolledTo);
    REQUIRE_FALSE(rig.stripOnPage.isInView(second.place));

    REQUIRE(rig.app.workspace.loopedPlaces() == PlaceRange{5, 5});
    rig.app.workspace.togglePlay();
    rig.deliverAll();
    CHECK(rig.stripOnPage.isInView(second.place));
}

TEST_CASE("stopping shows the column that Undo or Redo led to while the strip stayed with the loop")
{
    enum class Then { stop, scrollAndStop, scrollRedoAndStop };
    for (const bool hasGroup : {false, true})
        for (const auto then : {Then::stop, Then::scrollAndStop, Then::scrollRedoAndStop}) {
            CAPTURE(hasGroup);
            CAPTURE(static_cast<int>(then));
            HeldCopyRig rig(hasGroup, {{0}, {4, 5}, {8}, {9}, {10}, {11}, {12}}, [](SongRig& before) {
                before.tap(OrderSlot{6, 0});
                before.press("Higher pattern number");
            });
            rig.undo();
            REQUIRE(rig.selected() == "2:2");
            rig.undo();
            REQUIRE(rig.shown() == 6);
            REQUIRE_FALSE(rig.strip.isInView(6));
            if (then != Then::stop) {
                rig.strip.turnPage(1);
                rig.strip.turnPage(-1);
            }
            if (then == Then::scrollAndStop) {
                rig.checkStopLeavesTheStrip();
                continue;
            }
            if (then == Then::scrollRedoAndStop)
                rig.redo();
            REQUIRE(rig.shown() == 6);
            REQUIRE_FALSE(rig.strip.isInView(6));
            rig.stop();
            CHECK(rig.strip.isInView(6));
        }
}

TEST_CASE("with Loop on, Undo of a copy by right click selects its source, and nothing scrolls, also when stopping")
{
    for (const bool hasGroup : {false, true})
        for (const bool isScrolled : {false, true})
            for (const OrderSlot second : {OrderSlot{2, 1}, OrderSlot{3, 1}}) { // Or in the column of the first copy.
                CAPTURE(hasGroup);
                CAPTURE(isScrolled);
                CAPTURE(second.place);
                HeldCopyRig rig(hasGroup);
                rig.rightClick(second);
                REQUIRE(rig.selected() == (second.place == 2 ? "3:2" : "4:2"));
                rig.strip.turnPage(1);
                if (!isScrolled)
                    rig.strip.turnPage(-1);
                const int before = rig.position();
                rig.undo();
                CHECK(rig.selected() == "4:4");
                rig.checkHeld();
                rig.undo();
                CHECK(rig.selected() == "2:2");
                rig.checkHeld();
                CHECK(rig.position() == before);
                rig.stop();
                CHECK(rig.position() == before);
                CHECK(rig.selected() == "2:2");
            }
}

TEST_CASE("stopping leaves the strip alone when the column of the latest copy is gone")
{
    for (const bool hasGroup : {false, true})
        for (const bool byUndo : {true, false}) {
            CAPTURE(hasGroup);
            CAPTURE(byUndo);
            HeldCopyRig rig(hasGroup);
            while (rig.strip.canTurnPage(1))
                rig.strip.turnPage(1);
            constexpr OrderSlot behindTheLast{7, 1};
            rig.rightClick(behindTheLast);
            REQUIRE(rig.selected() == "8:2");
            if (byUndo)
                rig.undo();
            else
                rig.penClick(behindTheLast); // Takes it out again.
            REQUIRE(rig.selected() == "4:4"); // The copy that it was a copy of.
            rig.checkStopLeavesTheStrip();
        }
}

TEST_CASE("stopping leaves a strip scrolled by hand alone when a column before the copy has gone")
{
    for (const bool hasGroup : {false, true}) {
        CAPTURE(hasGroup);
        HeldCopyRig rig(hasGroup);
        rig.strip.turnPage(1);
        rig.strip.turnPage(1);
        rig.strip.turnPage(-1);
        rig.penClick({2, 0});
        REQUIRE(rig.selected() == "3:4");
        rig.strip.turnPage(1);
        rig.strip.turnPage(1);
        rig.checkStopLeavesTheStrip();
    }
}

namespace {
// 60 short columns that play with Loop off, from the sixth one on. The two that come next have patterns of their own in
// the third row, so that it shows when one of them is taken for the copy. In two others, a copy also fits into the
// second row, between full slots.
struct LoopOffRig : MouseRig {
    static constexpr int firstPlace = 5, farAway = 341; // There, the places 9 to 26 are whole.
    static constexpr OrderSlot copy{21, 2};
    static constexpr std::array withRoom{8, 27}; // Cut off there, at the left and at the right.

    static Columns columns()
    {
        Columns all(60, {0, 1});
        all.at(firstPlace + 1).push_back(2);
        all.at(firstPlace + 2).push_back(3);
        for (const int place : withRoom)
            all.at(static_cast<std::size_t>(place)).pop_back();
        return all;
    }

    explicit LoopOffRig(const std::function<void(LoopOffRig&)>& before = [](LoopOffRig&) {}) : MouseRig(columns())
    {
        Song song = app.editor.song();
        song.findPattern(test::numbered(0))->at({tracksInPattern - 1, 3}) = PatternBreak{};
        open(song);
        before(*this);
        tap(OrderSlot{firstPlace, 1});
        app.workspace.togglePlay();
        runSteps(1);
        REQUIRE(heard() == firstPlace);
    }

    std::optional<int> heard() const { return app.workspace.playhead().place; }
    void playUntil(int place)
    {
        for (int step = 0; step < 300 && heard() != place; ++step)
            runSteps(1);
        REQUIRE(heard() == place);
    }

    juce::Viewport& viewport() { return test::find<juce::Viewport>(strip, ""); }
    int position() { return viewport().getViewPositionX(); }
    void scrollByHand() // As the wheel and a finger do.
    {
        viewport().setViewPosition(farAway, 0);
        REQUIRE_FALSE(strip.isInView(firstPlace));
    }
    void copyInto(OrderSlot slot)
    {
        rightClick(slot);
        REQUIRE(selected() == nameOf(slot));
        REQUIRE(patternIn(slot));
        CHECK(ear.last.isEmpty());
    }
    void copyFarAway()
    {
        scrollByHand();
        copyInto(copy);
        CHECK(position() == farAway);
    }
    void setLooping(bool loops)
    {
        app.workspace.setLooping(loops);
        deliverChanges();
    }
    void togglePlay()
    {
        app.workspace.togglePlay();
        run(framesPerStep / 2);
        deliverChanges();
    }

    static std::string nameOf(OrderSlot slot)
    {
        return std::to_string(slot.place + 1) + ":" + std::to_string(slot.row + 1);
    }
    std::optional<PatternId> patternIn(OrderSlot slot) const
    {
        return app.editor.song().order.at(static_cast<std::size_t>(slot.place)).at(slot.row);
    }
    // What the person sees and hears.
    std::string scene()
    {
        const auto place = heard();
        return "hears " + (place ? std::to_string(*place + 1) : "nothing") + ", sees " + selected() + ", strip at " +
               std::to_string(position());
    }
    // The selection, its notes and the strip stay while these columns begin.
    void checkStaysAt(OrderSlot slot, std::initializer_list<int> places)
    {
        const int before = position();
        for (const int place : places) {
            CAPTURE(place);
            playUntil(place);
            CHECK(selected() == nameOf(slot));
            CHECK(app.workspace.shownColumn() == app.editor.song().order.at(static_cast<std::size_t>(slot.place)));
            CHECK(position() == before);
        }
    }
    void checkFollowsTheMusic(int columnCount = 3)
    {
        for (int column = 0; column < columnCount; ++column) {
            runSteps(3);
            CAPTURE(scene());
            CHECK(shown() == heard());
            CHECK(strip.isInView(shown()));
        }
    }
};

struct Ending {
    std::string name;
    std::function<void(LoopOffRig&, OrderSlot held)> act;
};

// What ends the hold on an empty slot that was tapped.
std::vector<Ending> endings()
{
    const auto drag = [](LoopOffRig& rig, OrderSlot from, OrderSlot to) { rig.dragHolding(left, from, to); };
    const auto stopAndPlay = [](LoopOffRig& rig, bool fromPatternStart) {
        rig.app.toggles.set(Toggle::playFromPatternStart, fromPatternStart);
        rig.togglePlay();
        REQUIRE_FALSE(rig.app.workspace.isPlaying());
        rig.togglePlay();
    };
    return {
        {"a tap on a pattern", [](auto& rig, OrderSlot held) { rig.tap(OrderSlot{held.place + 2, 0}); }},
        {"a tap on a pattern in the same column", [](auto& rig, OrderSlot held) { rig.tap(OrderSlot{held.place, 0}); }},
        {"a tap on a number", [](auto& rig, OrderSlot held) { rig.tap(held.place + 2); }},
        {"a tap on the number of the same column", [](auto& rig, OrderSlot held) { rig.tap(held.place); }},
        {"a tap in the grid that moves the playhead",
         [](auto& rig, OrderSlot) {
             rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
             rig.app.workspace.tapSlot({0, 1});
             rig.deliverChanges();
         }},
        {"To start",
         [](auto& rig, OrderSlot) {
             rig.app.workspace.backToStart();
             rig.deliverChanges();
         }},
        {"Stop and Play where it stopped", [=](auto& rig, OrderSlot) { stopAndPlay(rig, false); }},
        {"Stop and Play from the start of the pattern", [=](auto& rig, OrderSlot) { stopAndPlay(rig, true); }},
        {"Paste (clone)", [](auto& rig, OrderSlot) { rig.press("Paste group as clones"); }},
        {"Paste (repeat)", [](auto& rig, OrderSlot) { rig.press("Paste group as repeats"); }},
        {"a pattern dropped in another column",
         [=](auto& rig, OrderSlot held) { drag(rig, {held.place + 2, 1}, {held.place + 1, 3}); }},
        {"a pattern dropped in the same column",
         [=](auto& rig, OrderSlot held) { drag(rig, {held.place + 2, 1}, {held.place, 3}); }},
        {"a pattern dropped into the very slot",
         [=](auto& rig, OrderSlot held) { drag(rig, {held.place + 2, 1}, held); }},
        {"a copy dropped into the very slot",
         [](auto& rig, OrderSlot held) { rig.dragHolding(withCtrl, {held.place + 2, 1}, held); }},
        {"Undo that shows another column",
         [](auto& rig, OrderSlot) {
             REQUIRE(rig.app.workspace.change(removeFromOrder(2)));
             rig.deliverChanges();
             rig.undo();
         }},
    };
}
} // namespace

TEST_CASE("with Loop off, the screen stays at a copy by right click while the music plays on")
{
    LoopOffRig rig;
    SUBCASE("after a scroll by hand")
    {
        rig.copyFarAway();
        rig.checkStaysAt(LoopOffRig::copy, {6, 7, 8});
        CHECK(rig.position() == LoopOffRig::farAway);
        CHECK(rig.slotInView(LoopOffRig::copy).isSelected);
    }
    SUBCASE("when the music goes over the edge of the view")
    {
        rig.copyInto({14, 2});
        rig.checkStaysAt({14, 2}, {13, 14, 15, 18, 20});
        CHECK(rig.position() == 0);
    }
    SUBCASE("when the music reaches the copy and goes past it")
    {
        rig.copyInto({8, 2});
        rig.checkStaysAt({8, 2}, {7, 8, 9, 10});
    }
    SUBCASE("when the copy gets another number")
    {
        rig.copyFarAway();
        rig.playUntil(6);
        rig.press("Lower pattern number");
        REQUIRE(rig.patternIn(LoopOffRig::copy) == test::numbered(0));
        rig.checkStaysAt(LoopOffRig::copy, {7, 8});
    }
}

TEST_CASE("with Loop off, a copy into a cut off column shows it whole, and there the song stays")
{
    for (const bool isAtTheLeft : {true, false}) {
        CAPTURE(isAtTheLeft);
        LoopOffRig rig;
        rig.scrollByHand();
        const OrderSlot cutOff{isAtTheLeft ? 8 : 27, 2};
        REQUIRE_FALSE(rig.strip.isInView(cutOff.place));
        rig.click(right, rig.inSlot(cutOff, isAtTheLeft ? 34.0f : 5.0f));
        REQUIRE(rig.selected() == LoopOffRig::nameOf(cutOff));
        CHECK(rig.strip.isInView(cutOff.place));
        rig.checkStaysAt(cutOff, {6, 7});
        CHECK(rig.strip.isInView(cutOff.place));
    }
}

TEST_CASE("a double right click takes nothing out of the column that a copy has moved under the pointer")
{
    constexpr int atOnce = 90;
    for (const bool plays : {false, true})
        for (const int place : LoopOffRig::withRoom) {
            CAPTURE(plays);
            CAPTURE(place);
            const OrderSlot cutOff{place, 1};
            LoopOffRig rig;
            if (!plays)
                rig.togglePlay();
            const auto before = rig.app.editor.snapshot();
            rig.scrollByHand();
            const auto pointer = rig.inSlot(cutOff, place == LoopOffRig::withRoom.front() ? 34.0f : 5.0f);
            rig.click(right, pointer);
            const auto copied = rig.order();
            CHECK(rig.patternIn(cutOff));
            CHECK(rig.position() != LoopOffRig::farAway);
            for (const auto shaken : {pointer, pointer.translated(3, 0), pointer.translated(-3, 3)})
                rig.click(right, shaken, atOnce);
            CHECK(rig.order() == copied);
            CHECK(rig.selected() == LoopOffRig::nameOf(cutOff));
            CHECK(rig.ear.last.isEmpty());

            rig.penClickAt(pointer); // A later pen click can remove the pattern now under the pointer.
            CHECK(rig.order() != copied);
            CHECK(rig.patternIn(cutOff));
            rig.undo();
            rig.undo();
            CHECK(rig.app.editor.song() == *before);
        }
}

TEST_CASE("a second right click clears the new repeat unless the song moved under the pointer")
{
    constexpr int atOnce = 90;
    for (const bool plays : {false, true})
        for (const int place : {59, 60})
            for (const bool isCutOff : {true, false}) {
                CAPTURE(plays);
                CAPTURE(place);
                CAPTURE(isCutOff);
                LoopOffRig rig;
                if (!plays)
                    rig.togglePlay();
                const auto before = rig.app.editor.snapshot();
                while (rig.strip.canTurnPage(1))
                    rig.strip.turnPage(1);
                if (isCutOff) // Ten units of it show.
                    rig.viewport().setViewPosition(place * songs::ColumnBox::width + 10 - rig.viewport().getWidth(), 0);
                REQUIRE(rig.strip.isInView(place) != isCutOff);
                const int position = rig.position();
                const auto pointer = rig.inSlot({place, 2}, 5);
                rig.click(right, pointer);
                CHECK(rig.patternIn({place, 2}));
                const bool hasMoved = rig.position() != position;
                CHECK(hasMoved == isCutOff); // A new column has its room at the end already.
                const auto copied = rig.order();
                rig.click(right, pointer, atOnce);
                if (!hasMoved) {
                    CHECK(rig.app.editor.song().order == before->order);
                    rig.undo();
                }
                CHECK(rig.order() == copied);
                rig.undo();
                CHECK(rig.app.editor.song() == *before);
            }
}

TEST_CASE("with Loop off, the next right click copies the copy with its changes, not what plays")
{
    LoopOffRig rig;
    rig.copyFarAway();
    const auto before = rig.app.editor.snapshot();
    const Pattern source = rig.patternAt({LoopOffRig::firstPlace, 1});
    REQUIRE(rig.patternAt(LoopOffRig::copy).slots == source.slots);
    rig.playUntil(7);
    rig.app.workspace.enterNote(Pitch{100});
    rig.deliverChanges();
    const Pattern changed = rig.patternAt(LoopOffRig::copy);
    CHECK(changed.slots != source.slots);
    rig.playUntil(8);

    constexpr OrderSlot next{23, 2};
    rig.copyInto(next);
    CHECK(rig.patternAt(next).slots == changed.slots);
    CHECK(rig.patternIn(next) == rig.patternIn(LoopOffRig::copy));
    CHECK(rig.patternAt({LoopOffRig::firstPlace, 1}).slots == changed.slots);
    for (const auto id : {test::numbered(0), test::numbered(2), test::numbered(3)})
        CHECK(*rig.app.editor.song().findPattern(id) == *before->findPattern(id));
    rig.checkStaysAt(next, {9, 10});
}

TEST_CASE("with Loop off, what ends the hold on an empty slot ends it on a copy by right click too")
{
    const auto prepare = [](LoopOffRig& rig) {
        rig.app.workspace.setGroup(PlaceRange{0, 1});
        rig.press("Copy group");
        rig.app.workspace.setGroup(std::nullopt);
    };
    for (const auto& [name, act] : endings())
        for (const bool isScrolled : {false, true})
            for (const bool isNextColumn : {false, true}) {
                CAPTURE(name);
                CAPTURE(isScrolled);
                CAPTURE(isNextColumn);
                const OrderSlot held{isScrolled ? LoopOffRig::copy.place : 14, 2};
                LoopOffRig copied(prepare), tapped(prepare);
                for (auto* rig : {&copied, &tapped})
                    if (isScrolled)
                        rig->scrollByHand();
                copied.copyInto(held);
                tapped.tap(held);
                for (auto* rig : {&copied, &tapped}) {
                    if (isNextColumn)
                        rig->playUntil(6);
                    act(*rig, held);
                }
                CHECK(copied.scene() == tapped.scene());
                for (int step = 0; step < 7; ++step) {
                    copied.runSteps(1);
                    tapped.runSteps(1);
                    CHECK(copied.scene() == tapped.scene());
                }
                copied.checkFollowsTheMusic();
            }
}

TEST_CASE("with Loop off, Stop after a copy by right click leaves the song where it is, and Play begins at the copy")
{
    for (const bool fromPatternStart : {false, true})
        for (const bool isNextColumn : {false, true}) {
            CAPTURE(fromPatternStart);
            CAPTURE(isNextColumn);
            LoopOffRig copied, tapped;
            copied.copyFarAway();
            tapped.scrollByHand();
            tapped.tap(LoopOffRig::copy);
            for (auto* rig : {&copied, &tapped}) {
                rig->app.toggles.set(Toggle::playFromPatternStart, fromPatternStart);
                if (isNextColumn)
                    rig->playUntil(6);
                rig->togglePlay();
                REQUIRE_FALSE(rig->app.workspace.isPlaying());
                CHECK(rig->selected() == "22:3");
                CHECK(rig->position() == LoopOffRig::farAway);
                rig->togglePlay();
            }
            CHECK(copied.scene() == tapped.scene());
        }
}

TEST_CASE("with Loop off, Undo of a copy by right click selects its source and follows the music, and Redo the copy")
{
    for (const bool isNextColumn : {false, true}) {
        CAPTURE(isNextColumn);
        LoopOffRig rig;
        const auto before = rig.app.editor.snapshot();
        rig.copyFarAway();
        const auto after = rig.app.editor.snapshot();
        rig.playUntil(7);
        rig.undo();
        CHECK(rig.app.editor.song() == *before);
        CHECK(haveSameIdentities(rig.app.editor.song(), *before));
        CHECK(rig.selected() == "6:2");
        if (isNextColumn) {
            rig.runSteps(6);
            CHECK(rig.selected() == "10:2"); // The music has not selected anything else.
        }
        CHECK(rig.position() == LoopOffRig::farAway);
        rig.redo();
        CHECK(rig.app.editor.song() == *after);
        CHECK(haveSameIdentities(rig.app.editor.song(), *after));
        CHECK(rig.selected() == "22:3");
        CHECK(rig.strip.isInView(LoopOffRig::copy.place));
        const int next = *rig.heard() + 1;
        rig.checkStaysAt(LoopOffRig::copy, {next, next + 1});
    }
}

namespace {
enum class Playing { no, withLoopOff, withLoopOn };
constexpr Playing playingOrNot[]{Playing::no, Playing::withLoopOff, Playing::withLoopOn};

void set(LoopOffRig& rig, Playing playing)
{
    if (playing == Playing::no)
        rig.togglePlay();
    if (playing == Playing::withLoopOn)
        rig.setLooping(true);
}
} // namespace

TEST_CASE("after Undo of a copy by right click, the next right click copies the same pattern into another slot")
{
    Playing playing = Playing::no;
    SUBCASE("stopped") {}
    SUBCASE("playing with Loop off")
    {
        playing = Playing::withLoopOff;
    }
    SUBCASE("playing with Loop on")
    {
        playing = Playing::withLoopOn;
    }
    LoopOffRig rig;
    set(rig, playing);
    const auto before = rig.app.editor.snapshot();
    const Pattern source = rig.patternAt({LoopOffRig::firstPlace, 1});
    constexpr OrderSlot wrong{12, 2}, meant{13, 3};
    rig.copyInto(wrong);
    rig.undo();
    CHECK(rig.selected() == "6:2");
    rig.copyInto(meant);
    CHECK_FALSE(rig.patternIn(wrong));
    CHECK(rig.patternAt(meant).slots == source.slots);
    rig.undo();
    CHECK(rig.app.editor.song() == *before);
    CHECK(haveSameIdentities(rig.app.editor.song(), *before));
    CHECK_FALSE(rig.app.editor.canUndo()); // The first copy was taken back already.
    CHECK(rig.selected() == "6:2");
}

TEST_CASE("after Undo of a copy by right click, a note never makes a new pattern in the slot that is empty again")
{
    for (const auto playing : playingOrNot)
        for (const bool isNextColumn : {false, true}) {
            CAPTURE(static_cast<int>(playing));
            CAPTURE(isNextColumn);
            LoopOffRig rig;
            set(rig, playing);
            const auto before = rig.app.editor.snapshot();
            constexpr OrderSlot wrong{12, 2};
            rig.copyInto(wrong);
            rig.undo();
            if (isNextColumn && playing != Playing::no)
                rig.runSteps(3);
            rig.app.workspace.enterNote(Pitch{100});
            rig.deliverChanges();
            CHECK_FALSE(rig.patternIn(wrong));
            CHECK(rig.app.editor.song().patterns.size() == before->patterns.size());
            CHECK(*rig.app.editor.song().findPattern(test::numbered(1)) != *before->findPattern(test::numbered(1)));
        }
}

TEST_CASE("Undo and Redo of a copy by right click select nothing when something else has been selected since")
{
    for (const auto playing : playingOrNot) {
        CAPTURE(static_cast<int>(playing));
        LoopOffRig rig;
        set(rig, playing);
        rig.copyInto({12, 2});
        rig.tap(OrderSlot{14, 0});
        rig.undo();
        CHECK(rig.selected().ends_with(":1"));
        CHECK(rig.selected() != "6:2");
        rig.tap(OrderSlot{12, 0});
        rig.redo();
        CHECK(rig.selected() == "13:1");
    }
}

TEST_CASE("Undo of several copies by right click goes back from each one to its source, and Redo forward again")
{
    for (const auto playing : playingOrNot) {
        CAPTURE(static_cast<int>(playing));
        LoopOffRig rig;
        set(rig, playing);
        rig.copyInto({12, 2});
        rig.copyInto({12, 3}); // In the same column
        rig.copyInto({14, 3});
        for (const std::string expected : {"13:4", "13:3", "6:2"}) {
            rig.undo();
            CHECK(rig.selected() == expected);
        }
        for (const std::string expected : {"13:3", "13:4", "15:4"}) {
            rig.redo();
            CHECK(rig.selected() == expected);
        }
    }
}

TEST_CASE("Loop that is switched on after a copy by right click plays what it does after a tap on an empty slot")
{
    for (const bool hasGroup : {false, true})
        for (const bool isNextColumn : {false, true}) {
            CAPTURE(hasGroup);
            CAPTURE(isNextColumn);
            LoopOffRig copied, tapped;
            for (auto* rig : {&copied, &tapped}) {
                if (hasGroup)
                    rig->app.workspace.setGroup(PlaceRange{4, 7});
                rig->scrollByHand();
            }
            copied.copyInto(LoopOffRig::copy);
            tapped.tap(LoopOffRig::copy);
            for (auto* rig : {&copied, &tapped}) {
                if (isNextColumn)
                    rig->playUntil(6);
                rig->setLooping(true);
            }
            CHECK(copied.app.workspace.loopedPlaces() == tapped.app.workspace.loopedPlaces());
            for (int step = 0; step < 16; ++step) {
                CHECK(copied.scene() == tapped.scene());
                if (step == 8)
                    for (auto* rig : {&copied, &tapped})
                        rig->setLooping(false);
                copied.runSteps(1);
                tapped.runSteps(1);
            }
            CHECK(copied.selected() == "22:3");
        }
}

TEST_CASE("when Loop is switched off, the screen stays at a copy by right click that was made with Loop on")
{
    for (const bool hasGroup : {false, true}) {
        CAPTURE(hasGroup);
        LoopOffRig rig;
        if (hasGroup)
            rig.app.workspace.setGroup(PlaceRange{4, 7});
        rig.setLooping(true);
        rig.copyFarAway();
        REQUIRE(rig.app.workspace.keepsPlayingSectionInView());
        rig.app.workspace.enterNote(Pitch{100});
        rig.deliverChanges();
        const Pattern expected = rig.patternAt(LoopOffRig::copy);
        rig.setLooping(false);
        rig.checkStaysAt(LoopOffRig::copy, {6, 7, 8, 9});
        CHECK(rig.position() == LoopOffRig::farAway);
        constexpr OrderSlot next{23, 2};
        rig.copyInto(next);
        CHECK(rig.patternAt(next).slots == expected.slots);
        rig.checkStaysAt(next, {10, 11});
    }
}

TEST_CASE("when Loop is switched off, the screen follows the music if a copy by right click is not shown any more")
{
    LoopOffRig rig;
    rig.setLooping(true);
    while (rig.strip.canTurnPage(1))
        rig.strip.turnPage(1);
    rig.copyInto({60, 2});
    rig.undo();
    REQUIRE(rig.shown() == LoopOffRig::firstPlace);
    rig.setLooping(false);
    for (const int next : {6, 7}) { // The strip stays where the person has scrolled it.
        rig.playUntil(next);
        CHECK(rig.shown() == next);
    }
}

namespace {
std::vector<Ending> waysToTakeOut()
{
    return {{"a pen click", [](auto& rig, OrderSlot slot) { rig.penClick(slot); }},
            {"DELETE", [](auto& rig, OrderSlot) { rig.press("Delete"); }}};
}

void takeOutSource(LoopOffRig& rig)
{
    REQUIRE(rig.app.workspace.change(removeFromColumn({LoopOffRig::firstPlace, 1})));
    rig.deliverChanges();
}
} // namespace

TEST_CASE("with Loop off, taking out a copy whose source is gone leaves the screen at its slot, as at any empty one")
{
    const std::vector<Ending> waysToFill{{"NEW", [](auto& rig, OrderSlot) { rig.press("New"); }},
                                         {"a note", [](auto& rig, OrderSlot slot) {
                                              rig.app.workspace.tapSlot({slot.row * tracksInPattern, 0});
                                              rig.app.workspace.enterNote(Pitch{100});
                                              rig.deliverChanges();
                                          }}};
    for (const auto& [name, act] : waysToTakeOut())
        for (const auto& [filledBy, fill] : waysToFill)
            for (const bool isNextColumn : {false, true}) {
                CAPTURE(name);
                CAPTURE(filledBy);
                CAPTURE(isNextColumn);
                LoopOffRig copied, tapped;
                copied.copyFarAway();
                tapped.scrollByHand();
                tapped.tap(LoopOffRig::copy);
                for (auto* rig : {&copied, &tapped}) {
                    takeOutSource(*rig);
                    if (isNextColumn)
                        rig->playUntil(6);
                }
                act(copied, LoopOffRig::copy);
                REQUIRE_FALSE(copied.patternIn(LoopOffRig::copy));
                for (int step = 0; step < 12; ++step) {
                    CHECK(copied.scene() == tapped.scene());
                    if (step == 7) {
                        CHECK(copied.selected() == "22:3");
                        for (auto* rig : {&copied, &tapped}) {
                            fill(*rig, LoopOffRig::copy);
                            CHECK(rig->patternIn(LoopOffRig::copy));
                        }
                    }
                    copied.runSteps(1);
                    tapped.runSteps(1);
                }
                copied.checkFollowsTheMusic();
            }
}

TEST_CASE("taking out the copy that a right click has just made does the same as Undo of it")
{
    for (const auto playing : playingOrNot)
        for (const auto& [name, takeOut] : waysToTakeOut())
            for (const OrderSlot copy : {OrderSlot{14, 2}, LoopOffRig::copy, OrderSlot{60, 2}}) {
                CAPTURE(static_cast<int>(playing));
                CAPTURE(name);
                CAPTURE(copy.place); // The last one gets a column of its own.
                LoopOffRig taken, undone;
                const auto before = taken.app.editor.snapshot();
                for (auto* rig : {&taken, &undone}) {
                    set(*rig, playing);
                    if (copy == LoopOffRig::copy)
                        rig->scrollByHand();
                    while (copy.place == 60 && rig->strip.canTurnPage(1))
                        rig->strip.turnPage(1);
                    rig->copyInto(copy);
                    if (playing != Playing::no)
                        rig->runSteps(3);
                }
                takeOut(taken, copy);
                undone.undo();
                CHECK(taken.app.editor.song().order == before->order);
                CHECK(taken.selected() == "6:2");
                CHECK(taken.scene() == undone.scene());
                for (int column = 0; playing != Playing::no && column < 3; ++column) {
                    taken.runSteps(3);
                    undone.runSteps(3);
                    CHECK(taken.scene() == undone.scene());
                }
                const OrderSlot meant{copy.place - 1, 3};
                const auto source = taken.app.workspace.selectedSlot();
                taken.copyInto(meant);
                CHECK(taken.patternAt(meant).slots == taken.patternAt(*source).slots);
            }
}

TEST_CASE("Undo of taking out a copy by right click brings the copy back and selects it, and Redo its source")
{
    for (const auto playing : playingOrNot)
        for (const auto& [name, takeOut] : waysToTakeOut()) {
            CAPTURE(static_cast<int>(playing));
            CAPTURE(name);
            LoopOffRig rig;
            set(rig, playing);
            const auto before = rig.app.editor.snapshot();
            rig.copyFarAway();
            rig.app.workspace.enterNote(Pitch{100});
            rig.deliverChanges();
            const auto edited = rig.app.editor.snapshot();
            takeOut(rig, LoopOffRig::copy);
            CHECK(rig.selected() == "6:2");
            rig.undo();
            CHECK(rig.app.editor.song() == *edited);
            CHECK(rig.selected() == "22:3");
            if (playing == Playing::withLoopOff)
                rig.checkStaysAt(LoopOffRig::copy, {6, 7});
            rig.redo();
            CHECK(rig.selected() == "6:2");
            for (const std::string expected : {"22:3", "22:3", "6:2"}) { // Taken out, the note, the copy
                rig.undo();
                CHECK(rig.selected() == expected);
            }
            CHECK(rig.app.editor.song() == *before);
            CHECK(rig.position() == LoopOffRig::farAway);
        }
}

TEST_CASE("taking out several copies by right click goes back from each one to its source")
{
    for (const auto& [name, takeOut] : waysToTakeOut()) {
        CAPTURE(name);
        LoopOffRig rig;
        for (const OrderSlot copy : {OrderSlot{12, 2}, OrderSlot{12, 3}, OrderSlot{14, 3}})
            rig.copyInto(copy);
        for (const std::string expected : {"13:4", "13:3", "6:2"}) {
            takeOut(rig, *rig.app.workspace.selectedSlot());
            CHECK(rig.selected() == expected);
        }
    }
}

namespace {
void pressReturnOnDelete(LoopOffRig& rig, bool isLetGo)
{
    juce::Component& button = test::find(rig.area, "Delete");
    button.keyPressed(KeyPress{KeyPress::returnKey});
    if (isLetGo)
        button.keyStateChanged(false); // No key is really down.
    test::deliverMessages();
    rig.deliverChanges();
}

// Copies of copies, each selected by taking out the next one.
std::unique_ptr<LoopOffRig> withThreeCopies()
{
    auto rig = std::make_unique<LoopOffRig>();
    rig->togglePlay();
    for (const OrderSlot copy : {OrderSlot{12, 2}, OrderSlot{12, 3}, OrderSlot{14, 3}})
        rig->copyInto(copy);
    return rig;
}
} // namespace

TEST_CASE("a double click on DELETE takes out one copy by right click, and not its source as well")
{
    const auto rig = withThreeCopies();
    for (const std::string expected : {"13:4", "13:3", "6:2"}) {
        for (const int clicks : {1, 2, 3})
            rig->press("Delete", clicks);
        CHECK(rig->selected() == expected);
        CHECK(rig->patternIn(*rig->app.workspace.selectedSlot()));
    }
    rig->press("Delete"); // A click of its own
    CHECK_FALSE(rig->patternIn({LoopOffRig::firstPlace, 1}));
}

TEST_CASE("Return that is held on DELETE takes out one copy by right click, and not its source as well")
{
    const auto rig = withThreeCopies();
    for (const std::string expected : {"13:4", "13:3", "6:2"}) {
        for (const bool isLetGo : {false, false, true})
            pressReturnOnDelete(*rig, isLetGo);
        CHECK(rig->selected() == expected);
        CHECK(rig->patternIn(*rig->app.workspace.selectedSlot()));
    }
    pressReturnOnDelete(*rig, true);
    CHECK_FALSE(rig->patternIn({LoopOffRig::firstPlace, 1}));
}

TEST_CASE("a screen reader can press DELETE again after a double click that took out a copy by right click")
{
    const auto rig = withThreeCopies();
    for (const int clicks : {1, 2})
        rig->press("Delete", clicks);
    REQUIRE(rig->selected() == "13:4");
    test::find(rig->area, "Delete").triggerClick(); // What JUCE does for one.
    test::deliverMessages();
    rig->deliverChanges();
    CHECK(rig->selected() == "13:3");
}

TEST_CASE("quick clicks on DELETE still take out one pattern after the other when none is a fresh copy")
{
    LoopOffRig rig;
    rig.togglePlay();
    rig.tap(12); // The whole column
    const auto before = rig.app.editor.song().order.size();
    for (const int clicks : {1, 2, 3})
        rig.press("Delete", clicks);
    CHECK(rig.app.editor.song().order.size() == before - 3);
}

TEST_CASE("the Delete key takes out no pattern, also held down on a copy by right click")
{
    const auto rig = withThreeCopies();
    const auto before = rig->app.editor.snapshot();
    for (const int key : {KeyPress::deleteKey, KeyPress::backspaceKey})
        for (int repeat = 0; repeat < 5; ++repeat)
            CHECK(grid::handleKey(KeyPress{key}, rig->app.workspace));
    rig->deliverChanges();
    CHECK(rig->app.editor.song().order == before->order);
    CHECK(rig->selected() == "15:4");
}

TEST_CASE("DELETE leaves the frame at the slot of a copy when it is not the copy or something has been selected since")
{
    const std::vector<Ending> before{
        {"another pattern was selected",
         [](auto& rig, OrderSlot copy) {
             rig.tap(OrderSlot{24, 0});
             rig.tap(copy);
         }},
        {"another pattern was dropped there", [](auto& rig, OrderSlot copy) { rig.dragHolding(left, {24, 0}, copy); }},
        {"another number was chosen there", [](auto& rig, OrderSlot) { rig.press("Lower pattern number"); }},
        {"the source is gone", [](auto& rig, OrderSlot) { takeOutSource(rig); }},
        {"another pattern is where the source was",
         [](auto& rig, OrderSlot) {
             REQUIRE(rig.app.workspace.change(setInOrder({LoopOffRig::firstPlace, 1}, test::numbered(3))));
             rig.deliverChanges();
         }},
    };
    for (const auto& [name, act] : before) {
        CAPTURE(name);
        LoopOffRig rig;
        rig.togglePlay();
        rig.copyFarAway();
        act(rig, LoopOffRig::copy);
        REQUIRE(rig.selected() == "22:3");
        rig.press("Delete");
        CHECK_FALSE(rig.patternIn(LoopOffRig::copy));
        CHECK(rig.selected() == "22:3");
        CHECK(rig.position() == LoopOffRig::farAway);
    }
    INFO("A right click on another pattern takes out that one.");
    LoopOffRig rig;
    rig.togglePlay();
    rig.copyFarAway();
    rig.penClick({24, 0});
    CHECK(rig.selected() == "22:3");
    rig.tap(OrderSlot{24, 1});
    rig.penClick(LoopOffRig::copy);
    CHECK_FALSE(rig.patternIn(LoopOffRig::copy));
    CHECK(rig.selected() == "25:2");
}

TEST_CASE("with Loop off, Undo of a copy behind the last column shows its source, and then the column that plays")
{
    for (const bool isNextColumn : {false, true}) {
        CAPTURE(isNextColumn);
        LoopOffRig rig;
        const auto before = rig.app.editor.snapshot();
        while (rig.strip.canTurnPage(1))
            rig.strip.turnPage(1);
        rig.copyInto({60, 2});
        CHECK(rig.strip.isInView(60));
        if (isNextColumn)
            rig.checkStaysAt({60, 2}, {6, 7});
        rig.undo();
        CHECK(rig.app.editor.song() == *before);
        CHECK(haveSameIdentities(rig.app.editor.song(), *before));
        CHECK(rig.selected() == "6:2");
        const int next = *rig.heard() + 1;
        rig.playUntil(next);
        CHECK(rig.selected() == LoopOffRig::nameOf({next, 1}));
    }
}

namespace {
// A copy into the wrong slot, then Undo, and a copy into the slot that was meant, at once or some columns later. By
// then, the frame has gone on with the music in the row of the source. Where that is empty, there is nothing to copy.
void checkUndoLeavesTheStrip(const std::function<void(LoopOffRig&)>& prepare, bool isRowEmptyLater = false)
{
    for (const bool isLater : {false, true}) {
        CAPTURE(isLater);
        LoopOffRig rig;
        rig.scrollByHand();
        prepare(rig);
        const auto before = rig.app.editor.snapshot();
        const std::string source = rig.selected();
        rig.copyInto(LoopOffRig::copy);
        if (rig.app.workspace.isPlaying())
            rig.runSteps(3);
        rig.undo();
        CHECK(rig.app.editor.song() == *before);
        CHECK(rig.selected() == source);
        CHECK(rig.position() == LoopOffRig::farAway);
        for (int column = 0; isLater && rig.app.workspace.isPlaying() && column < 3; ++column) {
            rig.runSteps(3);
            CHECK(rig.shown() == rig.heard()); // The notes follow the music.
            CHECK(rig.position() == LoopOffRig::farAway);
        }
        if (isLater && isRowEmptyLater)
            continue;
        rig.copyInto({LoopOffRig::copy.place + 1, 3});
        CHECK(rig.position() == LoopOffRig::farAway);
    }
}
} // namespace

TEST_CASE("Undo of a copy by right click leaves a scrolled song where it is, with the source out of view")
{
    checkUndoLeavesTheStrip([](LoopOffRig&) {});
}

TEST_CASE("Undo of a copy by right click leaves a scrolled song where it is, with the source out of view and stopped")
{
    checkUndoLeavesTheStrip([](LoopOffRig& rig) { rig.togglePlay(); });
}

TEST_CASE("Undo of the last of several copies by right click leaves a scrolled song where it is")
{
    const auto placeTwo = [](LoopOffRig& rig) {
        rig.copyInto({12, 2});
        rig.runSteps(3);
        rig.copyInto({14, 2});
    };
    checkUndoLeavesTheStrip(placeTwo, true);
}

TEST_CASE("Undo of a copy by right click leaves a scrolled song where it is, also after Redo")
{
    LoopOffRig rig;
    rig.copyFarAway();
    rig.undo();
    rig.redo();
    CHECK(rig.selected() == "22:3");
    rig.undo();
    rig.playUntil(7);
    CHECK(rig.position() == LoopOffRig::farAway);
}

TEST_CASE("after Undo of a copy by right click, a song that followed the music follows it again")
{
    for (const int copyCount : {1, 2}) {
        CAPTURE(copyCount);
        LoopOffRig copied, control;
        copied.copyInto({14, 2});
        if (copyCount == 2)
            copied.copyInto({15, 2});
        for (auto* rig : {&copied, &control})
            rig->playUntil(10);
        for (int count = 0; count < copyCount; ++count) {
            copied.undo();
            CHECK(copied.position() == 0);
        }
        for (int column = 0; column < 20; ++column) { // Over the turn of the page
            copied.runSteps(3);
            control.runSteps(3);
            CHECK(copied.scene() == control.scene());
        }
        CHECK(copied.position() > 0);
    }
    INFO("The music has left the view while the copy was on screen.");
    LoopOffRig rig;
    rig.copyInto({14, 2});
    rig.playUntil(20);
    REQUIRE(rig.position() == 0);
    rig.undo();
    CHECK(rig.position() == 0);
    rig.checkFollowsTheMusic();
}

TEST_CASE("Undo of a copy by right click scrolls nothing either when something else has been selected since")
{
    for (const OrderSlot other : {OrderSlot{24, 0}, OrderSlot{LoopOffRig::copy.place, 0}}) {
        CAPTURE(other.place);
        LoopOffRig rig;
        rig.togglePlay();
        rig.copyFarAway();
        rig.tap(other);
        rig.viewport().setViewPosition(0, 0);
        rig.undo();
        CHECK(rig.position() == 0);
    }
}

TEST_CASE("after Undo of a copy by right click, the song scrolls again for whatever moves it otherwise")
{
    LoopOffRig rig;
    rig.copyFarAway();
    rig.playUntil(6);
    rig.undo();
    rig.playUntil(7);
    REQUIRE(rig.position() == LoopOffRig::farAway);
    bool isMusicNext = true; // No part may return, or doctest never finds those behind it.
    SUBCASE("a scroll by hand back to the music")
    {
        rig.viewport().setViewPosition(0, 0);
        rig.playUntil(17);
    }
    SUBCASE("a tap on a pattern")
    {
        rig.tap(OrderSlot{24, 0});
        rig.playUntil(26);
    }
    SUBCASE("Stop and Play")
    {
        rig.togglePlay();
        CHECK(rig.position() == LoopOffRig::farAway);
        rig.togglePlay();
    }
    SUBCASE("Undo of another edit")
    {
        rig.togglePlay(); // While the song plays, the screen goes with the music instead.
        REQUIRE(rig.app.workspace.change(removeFromOrder(40)));
        rig.deliverChanges();
        rig.undo();
        CHECK(rig.shown() == 40);
        CHECK(rig.strip.isInView(40));
        isMusicNext = false;
    }
    SUBCASE("Redo of the copy")
    {
        rig.viewport().setViewPosition(0, 0);
        rig.redo();
        CHECK(rig.selected() == "22:3");
        CHECK(rig.strip.isInView(LoopOffRig::copy.place));
        isMusicNext = false;
    }
    if (isMusicNext)
        rig.checkFollowsTheMusic(12);
}

TEST_CASE("Stop scrolls nothing after Undo of a copy by right click, also when an earlier copy is in the same column")
{
    for (const bool hasGroup : {false, true}) {
        CAPTURE(hasGroup);
        HeldCopyRig rig(hasGroup);
        const int position = rig.position();
        rig.rightClickCutOff({3, 1});
        REQUIRE(rig.selected() == "4:2");
        rig.undo();
        CHECK(rig.selected() == "4:4");
        REQUIRE_FALSE(rig.strip.isInView(3));
        rig.stop();
        CHECK(rig.position() == position);
    }
}

TEST_CASE("a copy into the column that plays shows it whole when it was cut off, unless Loop holds the song")
{
    for (const bool loops : {false, true}) {
        CAPTURE(loops);
        LoopOffRig rig;
        rig.setLooping(loops);
        const int position = LoopOffRig::firstPlace * songs::ColumnBox::width + 20;
        rig.viewport().setViewPosition(position, 0);
        rig.click(right, rig.inSlot({LoopOffRig::firstPlace, 2}, 34));
        REQUIRE(rig.selected() == "6:3");
        CHECK(rig.strip.isInView(LoopOffRig::firstPlace) == !loops);
        CHECK((rig.position() == position) == loops);
    }
}

TEST_CASE("a copy that Redo brings back into the column that plays is shown whole, unless Loop holds the song")
{
    for (const bool loops : {false, true})
        for (const bool wasTakenOut : {false, true}) { // Then Undo brings it back.
            CAPTURE(loops);
            CAPTURE(wasTakenOut);
            LoopOffRig rig;
            rig.setLooping(loops);
            rig.copyInto({LoopOffRig::firstPlace, 2});
            if (wasTakenOut)
                rig.press("Delete");
            else
                rig.undo();
            rig.scrollByHand();
            if (wasTakenOut)
                rig.undo();
            else
                rig.redo();
            REQUIRE(rig.heard() == LoopOffRig::firstPlace);
            CHECK(rig.selected() == "6:3");
            CHECK(rig.strip.isInView(LoopOffRig::firstPlace) == !loops);
            CHECK((rig.position() == LoopOffRig::farAway) == loops);
        }
}

TEST_CASE("a pen click on a pattern takes that one out, wherever the frame is, and the frame stays")
{
    inEachRowAndSituation([](int row, const Situation& situation) {
        const Columns columns{{0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 11}};
        for (const int place : {0, 1, 2}) {
            CAPTURE(place);
            auto expected = columns;
            at(expected, {place, row}) = none;
            checkGesture(columns, situation, expected, "2:2", [&](MouseRig& rig) {
                const auto patterns = rig.app.editor.song().patterns;
                rig.penClick({place, row});
                CHECK(rig.app.editor.song().patterns == patterns); // It leaves the slot and not the song.
            });
        }
    });
}

TEST_CASE("a column goes away with its last pattern, and the frame stays on its pattern")
{
    const Columns columns{{0}, {4, 5}, {8}};
    const Columns withoutFirst{{4, 5}, {8}}, withoutLast{{0}, {4, 5}};
    for (const auto& situation : situations) {
        if (situation.hasGroup) // The group loses a column, which another test looks at.
            continue;
        checkGesture(columns, situation, withoutFirst, "1:2", [](auto& rig) { rig.penClick({0, 0}); });
        checkGesture(columns, situation, withoutLast, "2:2", [](auto& rig) { rig.penClick({2, 0}); });
    }
    SUBCASE("and so does what DELETE takes out")
    {
        MouseRig rig(columns, {"", false, false, true});
        REQUIRE(rig.deleteSays() == "DELETE 1-2");
        rig.penClick({0, 0});
        CHECK(rig.order() == "04/05 08");
        CHECK(rig.deleteSays() == "DELETE 1-1");
        rig.undo();
        CHECK(rig.deleteSays() == "DELETE 1-2");
    }
    SUBCASE("and with the pattern that has the frame, the next column is shown, as after DELETE")
    {
        MouseRig rig(Columns{{0}, {none, 5}, {8, 9}});
        rig.penClick(framed);
        CHECK(rig.order() == "00 08/09");
        CHECK(rig.selected() == "2:2");
        rig.undo();
        CHECK(rig.order() == "00 --/05 08/09");
    }
}

TEST_CASE("a double pen click on a pattern only takes it out, and one after a rest puts a copy into the empty slot")
{
    constexpr int atOnce = 100;
    for (int row = 0; row < rowCount; ++row) {
        CAPTURE(row);
        MouseRig rig(Columns{{0, 1}, {4, 5}, {8, 9, 10, 11}});
        const auto before = rig.app.editor.snapshot();
        const auto pattern = rig.middleOf(OrderSlot{2, row});
        rig.penClickAt(pattern);
        const auto without = rig.order();
        CHECK(rig.boxesInView() == without);
        for (const auto shaken : {pattern, pattern.translated(7, 0), pattern.translated(-5, 5)})
            rig.penClickAt(shaken, atOnce);
        CHECK(rig.order() == without);
        CHECK(rig.ear.last.isEmpty());
        rig.undo(); // One step
        CHECK(*rig.app.editor.snapshot() == *before);

        rig.penClickAt(pattern, atOnce); // Undo has brought it back, so this is no second one.
        CHECK(rig.order() == without);
        rig.tap(framed);
        rig.penClickAt(pattern);
        CHECK(rig.patternAt({2, row}).slots == rig.patternAt(framed).slots);
    }
}

TEST_CASE("right after a pen click that took out a pattern, one on another pattern of the column counts")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8, 9, 10, 11}, {12}});
    for (int row = rowCount; --row > 0;)
        rig.penClick({2, row}, 100);
    CHECK(rig.order() == "00/01 04/05 08 12");
    rig.penClick({3, 1}, 100); // Or on an empty slot.
    CHECK(rig.order() == "00/01 04/05 08 12/02");
}

#if JUCE_MAC
TEST_CASE("a Ctrl-drag beside a pattern that was just removed still copies")
{
    const test::DoubleClickTime time{500};
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    rig.penClickAt(rig.inSlot({1, 0}, songs::SlotBox::width - 2));
    REQUIRE(rig.order() == "00/01 --/05 08");

    rig.mouse.held = Mods{withCtrl};
    rig.mouse.press(rig.inSlot({2, 0}, 2), 100);
    rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 2}));
    rig.mouse.release();
    rig.deliverChanges();

    REQUIRE(rig.order() == "00/01/02 --/05 08");
    CHECK(rig.patternAt({0, 2}).slots == rig.patternAt({2, 0}).slots);
}
#endif

TEST_CASE("after a pen click that took out a column, one on what has moved up counts after half a second at most")
{
    // How long a double click may take, and how long a pen click on another column does nothing
    for (const auto& [doubleClick, elsewhere] : {std::pair{400, 400}, {900, 500}}) {
        CAPTURE(doubleClick);
        const test::DoubleClickTime time{doubleClick};
        const auto takenOut = [] {
            auto rig = std::make_unique<MouseRig>(Columns{{0}, {4, 5}, {8}, {9}, {10}});
            rig->penClick({2, 0});
            REQUIRE(rig->order() == "00 04/05 09 10");
            return rig;
        };
        const auto other = takenOut();
        other->penClick({3, 0}, elsewhere);
        CHECK(other->order() == "00 04/05 09 10");
        other->penClick({3, 0}, 1);
        CHECK(other->order() == "00 04/05 09");

        const auto same = takenOut();
        same->penClick({2, 0}, doubleClick);
        CHECK(same->order() == "00 04/05 09 10");
        same->penClick({2, 0}, 1);
        CHECK(same->order() == "00 04/05 10");
        same->undo();
        same->undo();
        CHECK(same->order() == "00 04/05 08 09 10");
        CHECK_FALSE(same->app.editor.canUndo());
    }
}

TEST_CASE("after a pen click that took out a column, one to the left of it counts at once")
{
    MouseRig rig(Columns{{0}, {4, 5}, {8}, {9}, {10}});
    rig.penClick({2, 0});
    rig.penClick({1, 0}, 100); // Nothing has moved there.
    CHECK(rig.order() == "00 --/05 09 10");
}

TEST_CASE("after the last column goes, a pen click in the blank space behind it puts a copy there at once")
{
    const test::DoubleClickTime time{500};
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    REQUIRE(rig.selected() == "2:2");
    rig.penClick({2, 0});
    REQUIRE(rig.order() == "00/01 04/05");
    rig.penClick({6, 2}, 100);
    REQUIRE(rig.order() == "00/01 04/05 --/--/02");
    CHECK(rig.patternAt({2, 2}).slots == rig.patternAt(framed).slots);
}

TEST_CASE("when a pen click finds the song shorter and takes nothing out, the next one counts at once")
{
    MouseRig rig(Columns{{0}, {4, 5}, {8}});
    rig.dragHolding(withCtrl, framed, OrderSlot{3, 0});
    REQUIRE(rig.order() == "00 04/05 08 01");
    rig.tap(framed); // Undo need not move the selection off the last column during the press.
    rig.mouse.usePen();
    rig.pressHolding(right, {0, 0});
    rig.app.workspace.undo();
    REQUIRE(rig.boxesInView() == "00 04/05 08 01"); // The strip has not heard of it when the button goes up.
    rig.mouse.release();
    rig.deliverChanges();
    REQUIRE(rig.order() == "00 04/05 08");
    rig.penClick({2, 0}, 100);
    CHECK(rig.order() == "00 04/05");
}

TEST_CASE("the time for a second pen click begins when the column goes, however long the button was held")
{
    const int atOnce = 100, limit = juce::MouseEvent::getDoubleClickTimeout(), heldFor = limit + 500;
    MouseRig rig(Columns{{0}, {4, 5}, {8}, {9}, {10}});
    rig.mouse.usePen();
    rig.pressHolding(right, {2, 0});
    rig.mouse.hold(heldFor);
    rig.mouse.release();
    rig.deliverChanges();
    REQUIRE(rig.order() == "00 04/05 09 10");
    rig.penClick({2, 0}, heldFor + atOnce);
    CHECK(rig.order() == "00 04/05 09 10");
    rig.penClick({2, 0}, limit);
    CHECK(rig.order() == "00 04/05 10");
}

TEST_CASE("Undo brings the column back under the pointer, so a pen click right after it counts")
{
    MouseRig rig(Columns{{0}, {4, 5}, {8}, {9}});
    rig.penClick({2, 0});
    REQUIRE(rig.order() == "00 04/05 09");
    rig.undo();
    rig.penClick({3, 0}, 100);
    CHECK(rig.order() == "00 04/05 08");
}

TEST_CASE("the last pattern of the song stays, and the message says why")
{
    MouseRig rig(Columns{{0}, {none, 5}});
    rig.penClick({0, 0});
    REQUIRE(rig.order() == "--/05");
    rig.penClick({0, 1});
    CHECK(rig.order() == "--/05");
    CHECK(rig.ear.last == "A song needs at least one pattern.");
}

TEST_CASE("a pen click on an empty slot copies nothing unless a single pattern has the frame, and says so")
{
    MouseRig rig(Columns{{0}, {4, 5}, {8}});
    SUBCASE("a whole column has it, as in a song that was just opened")
    {
        rig.tap(1);
    }
    SUBCASE("an empty slot has it")
    {
        rig.tap(OrderSlot{0, 3});
    }
    const auto selected = rig.selected();
    for (const OrderSlot empty : {OrderSlot{0, 1}, {2, 3}, {3, 0}}) {
        rig.ear.last.clear();
        rig.penClick(empty);
        CHECK(rig.ear.last == "Tap one pattern in the song first.");
    }
    CHECK(rig.order() == "00 04/05 08");
    CHECK(rig.selected() == selected);
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.penClick({1, 0}); // Taking one out needs no frame.
    CHECK(rig.order() == "00 --/05 08");
}

TEST_CASE("a pen click far behind the last column counts as one right behind it")
{
    MouseRig rig(Columns{{0}, {4, 5}});
    rig.penClickAt(rig.middleOf(OrderSlot{9, 2}));
    CHECK(rig.order() == "00 04/05 --/--/01");
}

TEST_CASE("a pattern that is dragged with Ctrl stays, and a copy lands on an empty slot or in place of another one")
{
    inEachRowAndSituation([](int row, const Situation& situation) {
        const auto columns = songWithRoomIn(row);
        for (const OrderSlot to : {OrderSlot{0, row}, {2, row}, {3, row}, {0, (row + 1) % rowCount},
                                   {2, (row + 1) % rowCount}, {1, 2}}) {
            CAPTURE(to.place);
            CAPTURE(to.row);
            auto expected = columns;
            at(expected, to) = lowestFree(columns);
            // Loop repeats the column on screen. So that stays, or the music would go along.
            const bool staysOnScreen = situation.plays && situation.loops && !situation.hasGroup && to.place != 1;
            const auto landing = std::to_string(to.place + 1) + ":" + std::to_string(to.row + 1);
            checkGesture(columns, situation, expected, staysOnScreen ? "2:2" : landing, [&](MouseRig& rig) {
                const auto patterns = rig.app.editor.song().patterns;
                rig.dragHolding(withCtrl, framed, to);
                CHECK(rig.patternAt(to).slots == rig.patternAt(framed).slots);
                for (const auto& pattern : patterns) // Also the one that was replaced.
                    CHECK(*rig.app.editor.song().findPattern(pattern.id) == pattern);
            });
        }
    });
}

namespace {
struct Way {
    std::string name;
    std::function<void(MouseRig&, OrderSlot from, juce::Point<float> to)> drag;
    bool copies;
};

std::vector<Way> waysToDrag()
{
    const auto holding = [](int keysAndButtons) {
        return [=](MouseRig& rig, OrderSlot from, auto to) { rig.dragHolding(keysAndButtons, from, to); };
    };
    return {
        {"the left button alone", holding(left), false},
        {"Ctrl", holding(withCtrl), true},
#if JUCE_MAC
        {"Option", holding(left | Mods::altModifier), true},
#else
        {"Alt", holding(left | Mods::altModifier), false},
#endif
        {"the middle button", holding(middle), true},
        {"a click and another press", [](auto& rig, auto from, auto to) { rig.clickPressAndDrag(from, to); }, true},
        {"Drag: Copy",
         [](auto& rig, auto from, auto to) {
             rig.app.workspace.setDragAction(DragAction::copy);
             rig.dragHolding(left, from, to);
         },
         true},
        {"a finger with Drag: Copy",
         [](auto& rig, auto from, auto to) {
             rig.app.workspace.setDragAction(DragAction::copy);
             rig.strip.isFinger = [](const auto&) { return true; };
             rig.mouse.press(rig.middleOf(from));
             rig.mouse.hold(500); // Until it is picked up.
             rig.mouse.dragTo(to);
             rig.mouse.release();
             rig.deliverChanges();
         },
         true},
    };
}
struct CloneWay {
    const char* name;
    int keysAndButtons;
};

std::vector<CloneWay> waysToClone()
{
    return {
        {"Ctrl", withCtrl},
#if JUCE_MAC
        {"Option", left | Mods::altModifier},
#endif
        {"the middle button", middle},
    };
}
} // namespace

TEST_CASE("everything that copies in the grid of notes copies here too, in any row and from any column")
{
    for (const auto& [name, drag, copies] : waysToDrag())
        for (int row = 0; row < rowCount; ++row)
            for (const int place : {0, 2}) {
                CAPTURE(name);
                CAPTURE(row);
                CAPTURE(place);
                const Columns columns{{0, 1, 2, 3}, {4, 5, none, none}, {6, 7, 8, 9}};
                const OrderSlot from{place, row}, to{1, row == 3 ? 2 : 3};
                auto expected = columns;
                at(expected, to) = copies ? lowestFree(columns) : at(expected, from);
                if (!copies)
                    at(expected, from) = none;
                MouseRig rig(columns);
                drag(rig, from, rig.middleOf(to));
                CHECK(rig.order() == textOf(expected));
                CHECK(rig.selected() == (row == 3 ? "2:3" : "2:4"));
            }
}

namespace {
Columns withColumnAt(Columns columns, OrderSlot slot, int number)
{
    ColumnNumbers added(rowCount, none);
    added.at(static_cast<std::size_t>(slot.row)) = number;
    columns.insert(columns.begin() + slot.place, added);
    return columns;
}
} // namespace

TEST_CASE("a copy that is dropped between two columns gets one of its own there, in the row under the pointer")
{
    inEachRowAndSituation([](int row, const Situation& situation) {
        const auto columns = songWithRoomIn(row);
        for (const OrderSlot to : {OrderSlot{0, row}, {1, row}, {2, row}, {3, row}}) {
            CAPTURE(to.place);
            const auto expected = withColumnAt(columns, to, lowestFree(columns));
            const int framedAfter = to.place <= framed.place ? framed.place + 1 : framed.place;
            // Loop repeats the column on screen. So that stays, or the music would go along.
            const bool staysOnScreen = situation.plays && situation.loops && !situation.hasGroup;
            const auto selected = staysOnScreen ? std::to_string(framedAfter + 1) + ":2"
                                                : std::to_string(to.place + 1) + ":" + std::to_string(row + 1);
            // The group is the first two columns. What comes in between them belongs to it.
            std::optional<PlaceRange> group;
            if (situation.hasGroup)
                group = PlaceRange{to.place == 0 ? 1 : 0, framedAfter};
            const auto dragThere = [&](MouseRig& rig) {
                const auto original = rig.patternAt(framed);
                rig.dragHolding(withCtrl, framed, rig.between(to.place, row));
                CHECK(rig.patternAt(to).slots == original.slots);
                CHECK(rig.patternAt(to).identity != original.identity);
            };
            checkGesture(columns, situation, expected, selected, dragThere, group);
        }
    });
}

TEST_CASE("everything that moves or copies a pattern can put it between two columns")
{
    const Columns columns{{0, 1, 2, 3}, {4, 5, none, none}, {6, 7, 8, 9}};
    for (const auto& [name, drag, copies] : waysToDrag())
        for (const int place : {0, 1, 2}) {
            CAPTURE(name);
            CAPTURE(place);
            const OrderSlot to{place, 3};
            auto moved = withColumnAt(columns, to, 4);
            at(moved, {place <= 1 ? 2 : 1, 0}) = none;
            MouseRig rig(columns);
            drag(rig, {1, 0}, rig.between(place, 3));
            CHECK(rig.order() == textOf(copies ? withColumnAt(columns, to, lowestFree(columns)) : moved));
        }
}

TEST_CASE("a copy dragged far over the left edge makes a new column before the first, in every way that clones")
{
    const Columns columns{{0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 11}};
    const OrderSlot from{0, 1}, to{0, 3};
    const auto expected = withColumnAt(columns, to, lowestFree(columns));
    for (const auto& [name, keysAndButtons] : waysToClone()) {
        CAPTURE(name);
        MouseRig rig(columns);
        const auto start = rig.inSlot(from, 4); // Four units from the left rim of the first column.
        const auto overEdge = rig.inSlot(to, 4).translated(-20.0f, 0.0f);
        rig.mouse.held = Mods{keysAndButtons};
        rig.mouse.press(start);
        rig.mouse.dragTo(overEdge);
        rig.mouse.release();
        rig.mouse.held = Mods{left};
        rig.deliverChanges();
        CHECK(rig.order() == textOf(expected));
    }
}

TEST_CASE("a copy dragged far over the right edge from the last column lands where its mark shows")
{
    const Columns columns{{0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 11}};
    const OrderSlot from{2, 0}, to{3, 3};
    const auto expected = withColumnAt(columns, to, lowestFree(columns));
    for (const auto& [name, keysAndButtons] : waysToClone()) {
        CAPTURE(name);
        MouseRig rig(columns);
        const auto start = rig.inSlot(from, songs::SlotBox::width - 4); // Four units from the right rim.
        const auto overEdge = rig.inSlot({2, 3}, songs::SlotBox::width - 4).translated(800.0f, 0.0f);
        rig.mouse.held = Mods{keysAndButtons};
        rig.mouse.press(start);
        rig.mouse.dragTo(overEdge);
        REQUIRE(rig.marked() == songs::DropTarget{to, false});
        rig.mouse.release();
        rig.mouse.held = Mods{left};
        rig.deliverChanges();
        CHECK(rig.order() == textOf(expected));
    }
}

TEST_CASE("a pattern that is alone in its column can go between two others, and its old column goes away")
{
    const Columns columns{{0, 1}, {none, 5}, {8}, {9}};
    struct Case {
        OrderSlot from;
        int place, row;
        const char* order;
        const char* selected;
    };
    for (const auto& way : {Case{{1, 1}, 0, 2, "--/--/05 00/01 08 09", "1:3"},
                            {{1, 1}, 3, 1, "00/01 08 --/05 09", "3:2"},
                            {{1, 1}, 4, 0, "00/01 08 09 05", "4:1"},
                            {{3, 0}, 2, 0, "00/01 --/05 09 08", "3:1"},
                            // Right beside where it stood, only another row makes a difference.
                            {{1, 1}, 1, 1, "00/01 --/05 08 09", "1"},
                            {{1, 1}, 2, 1, "00/01 --/05 08 09", "1"},
                            {{1, 1}, 1, 3, "00/01 --/--/--/05 08 09", "2:4"},
                            {{1, 1}, 2, 3, "00/01 --/--/--/05 08 09", "2:4"}}) {
        CAPTURE(way.place);
        CAPTURE(way.row);
        MouseRig rig(columns);
        rig.tap(0);
        rig.dragHolding(left, way.from, rig.between(way.place, way.row));
        CHECK(rig.order() == way.order);
        CHECK(rig.selected() == way.selected);
        const bool isChanged = rig.order() != textOf(columns);
        CHECK(rig.app.editor.canUndo() == isChanged);
        if (isChanged)
            rig.undo();
        CHECK(rig.order() == textOf(columns));
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("the outer fifth of a slot on either side counts as between two columns, and the strip shows which it is")
{
    using songs::DropTarget, songs::DropSign;
    MouseRig rig(Columns{{0, 1, 2, 3}, {4, 5}, {8}});
    rig.pressHolding(middle, {1, 1});
    CHECK_FALSE(rig.marked());
    for (int row = 0; row < rowCount; ++row)
        for (const int place : {0, 2, 3})
            for (const int units : {0, 7, 8, 19, 31, 32, 38}) {
                CAPTURE(row);
                CAPTURE(place);
                CAPTURE(units);
                const bool isLeft = units < 8, isRight = units > 31 && place < 3; // The song ends there.
                const OrderSlot under{place + (isRight ? 1 : 0), row};
                rig.mouse.dragTo(rig.inSlot({place, row}, static_cast<float>(units)));
                CHECK(rig.marked() == DropTarget{under, isLeft || isRight});
                CHECK(rig.lifted().sign == (isLeft || isRight ? DropSign::none : DropSign::copy)); // Or on the line.
                const bool hasGap = rig.boxesInView().find("__") != std::string::npos;
                CHECK(hasGap == !(isLeft || isRight)); // The columns make no room, or the border would move away.
            }
    rig.type(KeyPress{KeyPress::escapeKey});
    CHECK_FALSE(rig.marked());
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.order() == "00/01/02/03 04/05 08");

    rig.pressHolding(left, {1, 1}); // What only moves, too.
    for (const int place : {0, 1, 2, 3})
        for (const int units : {0, 7, 8, 19, 31, 32, 38}) {
            CAPTURE(place);
            CAPTURE(units);
            const bool isLeft = units < 8, isRight = units > 31 && place < 3;
            rig.mouse.dragTo(rig.inSlot({place, 2}, static_cast<float>(units)));
            CHECK(rig.marked(true) == DropTarget{{place + (isRight ? 1 : 0), 2}, isLeft || isRight});
            CHECK(rig.slotInView({place, 2}).isGap == !(isLeft || isRight));
            CHECK_FALSE(rig.slotInView({place, 2}).copies);
            CHECK(rig.boxesInView().find("04/05") == std::string::npos); // It has left its slot.
        }
}

TEST_CASE("a small movement keeps a pattern in its slot, wherever in the slot it began")
{
    struct Case {
        float from, by; // In units, from the left edge of the slot
        const char *copied, *moved;
    };
    const char* const asBefore = "00/01 04/05 08/09";
    const char *const newBefore = "00/01 --/02 04/05 08/09", *const newAfter = "00/01 04/05 --/02 08/09";
    const char *const movedBefore = "00/01 --/05 04 08/09", *const movedAfter = "00/01 04 --/05 08/09";
    for (const auto& [from, by, copied, moved] :
         {Case{30, 5, asBefore, asBefore}, Case{30, 8, asBefore, asBefore}, Case{30, 9, newAfter, movedAfter},
          Case{5, -5, asBefore, asBefore}, Case{5, -8, asBefore, asBefore}, Case{5, -9, newBefore, movedBefore},
          // From the middle, the border is further away than that.
          Case{19, 12, asBefore, asBefore}, Case{19, 13, newAfter, movedAfter}, Case{19, -11, asBefore, asBefore},
          Case{19, -12, newBefore, movedBefore}})
        for (const int button : {middle, left}) {
            CAPTURE(from);
            CAPTURE(by);
            CAPTURE(button);
            MouseRig rig(Columns{{0, 1}, {4, 5}, {8, 9}});
            const auto start = rig.inSlot(framed, from);
            rig.mouse.held = Mods{button};
            rig.mouse.press(start);
            rig.mouse.dragTo(start.translated(by, 0));
            rig.mouse.release();
            rig.deliverChanges();
            CHECK(rig.order() == (button == middle ? copied : moved));
        }
}

TEST_CASE("up and down, a small movement keeps a pattern in its slot, and a straight drag in its column")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    for (const float units : {1.0f, 19.0f, 37.0f}) {
        CAPTURE(units);
        const auto start = rig.inSlot(framed, units).translated(0, 7); // Near the lower edge
        rig.mouse.held = Mods{middle};
        rig.mouse.press(start);
        rig.mouse.dragTo(start.translated(0, 8));
        CHECK_FALSE(rig.marked());
        rig.mouse.dragTo(start.translated(0, 9));
        CHECK(rig.marked() == songs::DropTarget{{1, 2}});
        rig.mouse.dragTo(start.translated(8 * (units < 19 ? -1.0f : 1.0f), 9)); // Over the rim, but not far enough.
        CHECK(rig.marked() == songs::DropTarget{{1, 2}});
        rig.mouse.dragTo(start);
        CHECK_FALSE(rig.marked());
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(rig.order() == "00/01 04/05 08");
        rig.mouse.held = Mods{left}; // A plain drag the same
        rig.mouse.press(start);
        rig.mouse.dragTo(start.translated(8 * (units < 19 ? -1.0f : 1.0f), 9));
        CHECK(rig.slotInView({1, 2}).isGap);
        rig.type(KeyPress{KeyPress::escapeKey});
        rig.mouse.release();
        rig.deliverChanges();
    }
}

TEST_CASE("letting go somewhere else than the last drag event drops the copy or move there")
{
    const Columns columns{{0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 11}};
    const int copy = lowestFree(columns);

    {
        MouseRig rig(columns);
        rig.mouse.held = Mods{middle};
        rig.mouse.press(rig.middleOf(framed));
        rig.mouse.dragTo(rig.between(2, 2));
        REQUIRE(rig.marked() == songs::DropTarget{{2, 2}, true});
        rig.mouse.releaseAt(rig.middleOf(OrderSlot{0, 3})); // From the border into a slot.
        rig.mouse.held = Mods{left};
        rig.deliverChanges();
        auto expected = columns;
        at(expected, {0, 3}) = copy;
        CHECK(rig.order() == textOf(expected));
    }

    {
        MouseRig rig(columns);
        rig.mouse.held = Mods{middle};
        rig.mouse.press(rig.middleOf(framed));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 3}));
        REQUIRE(rig.marked() == songs::DropTarget{{0, 3}, false});
        rig.mouse.releaseAt(rig.between(2, 2)); // From a slot to the border.
        rig.mouse.held = Mods{left};
        rig.deliverChanges();
        CHECK(rig.order() == textOf(withColumnAt(columns, {2, 2}, copy)));
    }

    {
        MouseRig rig(columns);
        rig.mouse.held = Mods{middle};
        rig.mouse.press(rig.middleOf(framed));
        rig.mouse.dragTo(rig.between(2, 2));
        REQUIRE(rig.marked() == songs::DropTarget{{2, 2}, true});
        rig.mouse.releaseAt(rig.middleOf(framed)); // Back where it began.
        rig.mouse.held = Mods{left};
        rig.deliverChanges();
        CHECK(rig.order() == textOf(columns));
        CHECK(rig.selected() == "2:2");
        CHECK_FALSE(rig.app.editor.canUndo());
    }

    {
        MouseRig rig(columns);
        rig.mouse.press(rig.middleOf(framed));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 2}));
        rig.mouse.releaseAt(rig.middleOf(OrderSlot{0, 3})); // A plain move, too.
        rig.deliverChanges();
        auto expected = columns;
        std::swap(at(expected, framed), at(expected, {0, 3}));
        CHECK(rig.order() == textOf(expected));
    }
}

TEST_CASE("a copy right beside its own column gives the same song as CLONE, when that finds the next slot taken")
{
    const Columns columns{{0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 11}};
    for (int row = 0; row < rowCount; ++row) {
        CAPTURE(row);
        MouseRig byMouse(columns), byButton(columns);
        byButton.tap(OrderSlot{1, row});
        byButton.press("Clone");
        byMouse.dragHolding(middle, {1, row}, byMouse.between(2, row));
        CHECK(byMouse.app.editor.song() == byButton.app.editor.song());
        CHECK(byMouse.selected() == byButton.selected());
    }
}

TEST_CASE("the drop does what the screen has shown before, for any song and any way")
{
    juce::Random dice{20261226};
    const auto within = [&](int size) { return static_cast<float>(dice.nextInt(size * 4)) / 4.0f; };
    for (int round = 0; round < 60; ++round) {
        CAPTURE(round);
        Columns columns;
        std::vector<OrderSlot> filled;
        int number = 0;
        for (int place = 1 + dice.nextInt(8); --place >= 0;) {
            ColumnNumbers rows(rowCount, none);
            for (int& slot : rows)
                slot = dice.nextInt(5) < 2 ? none : number++;
            if (std::ranges::all_of(rows, [](int slot) { return slot == none; }))
                rows.at(static_cast<std::size_t>(dice.nextInt(rowCount))) = number++;
            for (int row = 0; row < rowCount; ++row)
                if (rows.at(static_cast<std::size_t>(row)) != none)
                    filled.push_back({static_cast<int>(std::ssize(columns)), row});
            columns.push_back(rows);
        }
        const auto from = filled.at(static_cast<std::size_t>(dice.nextInt(static_cast<int>(filled.size()))));
        MouseRig rig(columns);
        const auto corner = rig.inSlot(from, 0).translated(0, -0.5f * songs::SlotBox::height);
        const auto firstCorner = rig.inSlot({0, 0}, 0);
        const bool copies = dice.nextInt(3) > 0;
        rig.mouse.held = Mods{copies ? middle : left};
        rig.mouse.press(corner.translated(within(songs::SlotBox::width), within(songs::SlotBox::height)));
        for (int movement = 0; movement < 4; ++movement)
            rig.mouse.dragTo(firstCorner.translated(within(12 * songs::SlotBox::width) - 20,
                                                    within(songs::ColumnBox::height + 20) - 20));

        auto expected = columns;
        const auto mark = rig.marked(true);
        if (mark && mark->isNewColumn) {
            expected = withColumnAt(columns, mark->slot, copies ? lowestFree(columns) : at(columns, from));
            if (!copies)
                at(expected, {from.place + (mark->slot.place <= from.place ? 1 : 0), from.row}) = none;
        } else if (mark && copies)
            at(expected, mark->slot) = lowestFree(columns);
        for (int place = 0; !copies && place <= std::ssize(columns); ++place)
            for (int row = 0; row < rowCount; ++row)
                if (rig.slotInView({place, row}).isGap)
                    std::swap(at(expected, {place, row}), at(expected, from));
        std::erase_if(expected, [](const auto& rows) { return std::ranges::count(rows, none) == rowCount; });
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(rig.order() == textOf(expected));
    }
}

TEST_CASE("while the song scrolls under what is dragged, the drop does what the screen shows at that moment")
{
    Columns columns;
    for (int number = 0; number < 180; number += 3)
        columns.push_back({number, number + 1, none, number + 2});
    enum class Way { clone, move, moveColumn };
    const auto check = [&](Way way, bool isToTheRight, float beyondTheEdge, int scrollings) {
        MouseRig rig(columns);
        if (!isToTheRight)
            rig.strip.turnPage(1);
        std::vector<int> inView;
        for (int place = 0; place < std::ssize(columns); ++place)
            if (rig.strip.isInView(place))
                inView.push_back(place);
        const OrderSlot from{isToTheRight ? inView.back() - 3 : inView.front() + 3, 0};
        const auto& viewport = test::find<juce::Viewport>(rig.strip, "");
        const auto y = rig.between(inView.front(), 1).y;
        const juce::Point<float> leftEdge{static_cast<float>(viewport.getX()), y};
        const juce::Point<float> rightEdge{static_cast<float>(viewport.getRight()), y};

        rig.mouse.held = Mods{way == Way::clone ? middle : left};
        rig.mouse.press(way == Way::moveColumn ? rig.middleOf(from.place) : rig.middleOf(from));
        for (int scrolled = 0; scrolled < scrollings; ++scrolled)
            rig.mouse.dragTo(isToTheRight ? rightEdge.translated(beyondTheEdge, 0)
                                          : leftEdge.translated(-beyondTheEdge, 0));
        REQUIRE_FALSE(rig.strip.isInView(isToTheRight ? inView.front() : inView.back()));

        auto expected = columns;
        const auto mark = rig.marked(way == Way::move);
        if (way == Way::move && mark && mark->isNewColumn) {
            at(expected, from) = none;
            expected = withColumnAt(expected, mark->slot, at(columns, from));
        } else if (way == Way::clone) {
            REQUIRE(mark);
            if (mark->isNewColumn)
                expected = withColumnAt(columns, mark->slot, lowestFree(columns));
            else
                at(expected, mark->slot) = lowestFree(columns);
        } else {
            std::optional<OrderSlot> gap; // The highest one, because a column that is dragged leaves four.
            for (int place = 0; place < std::ssize(columns); ++place)
                for (int row = 0; row < rowCount && !gap; ++row)
                    if (rig.columnInView(place) && rig.slotInView({place, row}).isGap)
                        gap = {place, row};
            REQUIRE(gap);
            if (way == Way::move) {
                std::swap(at(expected, *gap), at(expected, from));
            } else {
                const auto dragged = columns.at(static_cast<std::size_t>(from.place));
                expected.erase(expected.begin() + from.place);
                expected.insert(expected.begin() + gap->place, dragged);
            }
        }
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(rig.order() == textOf(expected));
    };
    for (const Way way : {Way::clone, Way::move, Way::moveColumn})
        for (const bool isToTheRight : {true, false})
            for (const float beyondTheEdge : {-10.0f, 15.0f}) // The further out, the faster it scrolls.
                for (int scrollings = 1; scrollings <= 8; ++scrollings) {
                    CAPTURE(static_cast<int>(way));
                    CAPTURE(isToTheRight);
                    CAPTURE(beyondTheEdge);
                    CAPTURE(scrollings);
                    check(way, isToTheRight, beyondTheEdge, scrollings);
                }
}

TEST_CASE("a new column right behind the one that plays is heard next, and then the song goes on")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}}, {"playing", true, false, false});
    REQUIRE(rig.app.workspace.playhead().place == 1);
    rig.dragHolding(middle, framed, rig.between(2, 1));
    REQUIRE(rig.order() == "00/01 04/05 --/02 08");
    for (const int place : {2, 3}) {
        rig.runSteps(stepCount);
        CHECK(rig.app.workspace.playhead().place == place);
    }
}

TEST_CASE("a new column inside a group leaves DELETE the group, and one beside it is what DELETE takes out next")
{
    const Situation withGroup{"with a group", false, false, true};
    struct Case {
        int place;
        const char* deleteSays;
    };
    for (const auto& [place, deleteSays] : {Case{0, "DELETE"}, Case{1, "DELETE 1-3"}, Case{2, "DELETE"}}) {
        CAPTURE(place);
        MouseRig rig(Columns{{0, 1}, {4, 5}, {8}}, withGroup);
        REQUIRE(rig.deleteSays() == "DELETE 1-2");
        rig.dragHolding(middle, framed, rig.between(place, 1));
        CHECK(rig.deleteSays() == deleteSays);
    }
}

TEST_CASE("a copy can be changed without touching the first one")
{
    for (const bool byRightClick : {true, false}) {
        CAPTURE(byRightClick);
        MouseRig rig(Columns{{0}, {4, 5}});
        const auto original = rig.patternAt(framed);
        if (byRightClick)
            rig.penClick({0, 2});
        else
            rig.dragHolding(withCtrl, framed, OrderSlot{0, 2});
        rig.app.workspace.showPlace(0);
        rig.put(2 * tracksInPattern, 7, test::noteWith(70));
        CHECK(rig.patternAt(framed) == original);
        CHECK(rig.patternAt({0, 2}).slots != original.slots);
    }
}

TEST_CASE("a pattern that is moved by a drag does not take the music along when Loop repeats the column on screen")
{
    const Situation loops{"playing, with Loop", true, true, false};
    const Columns columns{{0, 1}, {4, 5}, {8}};
    checkGesture(columns, loops, {{0, 1}, {4}, {8, 5}}, "2:2", [](auto& rig) { rig.drag(framed, OrderSlot{2, 1}); });
    checkGesture(columns, loops, {{0, 1}, {4, 8}, {5}}, "2:2", [](auto& rig) { rig.drag(framed, OrderSlot{2, 0}); });
    checkGesture(columns, loops, {{0, 1}, {4, none, 5}, {8}}, "2:3",
                 [](auto& rig) { rig.drag(framed, OrderSlot{1, 2}); }); // In the same column, the frame can go along.
    checkGesture({{0}, {4, 5}, {8}}, loops, {{4, 5}, {8, 0}}, "1:2",
                 [](auto& rig) { rig.drag(OrderSlot{0, 0}, OrderSlot{2, 1}); });

    SUBCASE("when its column goes away with it, there is nothing to stay on, so it is shown where it landed")
    {
        MouseRig rig(Columns{{0}, {none, 5}, {8}}, loops);
        rig.drag(framed, OrderSlot{2, 2});
        CHECK(rig.order() == "00 08/--/05");
        CHECK(rig.selected() == "2:3");
    }
}

TEST_CASE("the picture under the pointer shows before the drop whether it moves, swaps or copies")
{
    using songs::DropSign;
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    const auto cursor = [&] { return rig.strip.getComponentAt(rig.middleOf(framed))->getMouseCursor(); };
    CHECK(cursor() == juce::MouseCursor::NormalCursor);

    rig.pressHolding(left, framed);
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 1}));
    CHECK(rig.lifted().sign == DropSign::none);
    CHECK(rig.boxesInView() == "00/01 04 08/__");
    CHECK(cursor() == juce::MouseCursor::DraggingHandCursor);
    rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 0}));
    CHECK(rig.lifted().sign == DropSign::swap);
    CHECK(rig.boxesInView() == "__/01 04/00 08");
    rig.mouse.dragTo(rig.middleOf(framed));
    CHECK(rig.lifted().sign == DropSign::none);
    rig.mouse.release();

    for (const int held : {withCtrl, middle}) {
        CAPTURE(held);
        rig.pressHolding(held, framed);
        rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 1}));
        CHECK(rig.lifted().sign == DropSign::copy);
        CHECK(rig.lifted().number == 5);
        CHECK(rig.boxesInView() == "00/01 04/05 08/__");
        CHECK(cursor() == juce::MouseCursor::CopyingCursor);
        rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 0}));
        CHECK(rig.lifted().sign == DropSign::copy);
        CHECK(rig.boxesInView() == "__/01 04/05 08");
        rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 2}));
        CHECK(rig.boxesInView() == "00/01 04/05 08 --/--/__");
        rig.mouse.dragTo(rig.middleOf(framed)); // Letting go here changes nothing, and it looks like that.
        CHECK(rig.lifted().sign == DropSign::none);
        CHECK(rig.boxesInView() == "00/01 04/05 08");
        rig.mouse.release();
        rig.deliverChanges();
    }
    CHECK(rig.order() == "00/01 04/05 08");
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK(cursor() == juce::MouseCursor::NormalCursor);
}

TEST_CASE("the signs for copy and swap look different from each other and from none, also beside three digits")
{
    const auto pictureOf = [](songs::DropSign sign, int number) {
        songs::SlotBox box;
        box.show({.slot = {0, 0}, .number = number, .isLifted = true, .sign = sign});
        return box.createComponentSnapshot(box.getLocalBounds(), true, 2.0f);
    };
    const auto differences = [](const juce::Image& one, const juce::Image& other, juce::Range<int> across) {
        int count = 0;
        for (int y = 0; y < one.getHeight(); ++y)
            for (int x = across.getStart(); x < across.getEnd(); ++x)
                count += one.getPixelAt(x, y) != other.getPixelAt(x, y) ? 1 : 0;
        return count;
    };
    using songs::DropSign;
    constexpr int width = 2 * songs::SlotBox::width, sign = width - 28; // The sign is right of here.
    const auto plain = pictureOf(DropSign::none, 7), copy = pictureOf(DropSign::copy, 7),
               swap = pictureOf(DropSign::swap, 7);
    CHECK(differences(plain, copy, {sign, width}) > 200);
    CHECK(differences(plain, swap, {sign, width}) > 200);
    CHECK(differences(copy, swap, {sign, width}) > 40);
    // The numbers are to the left of the sign, so two of them differ there only.
    CHECK(differences(pictureOf(DropSign::copy, 888), pictureOf(DropSign::copy, 111), {sign, width}) == 0);
}

TEST_CASE("a drag is never a right click")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    const juce::Point<float> outside{rig.middleOf(OrderSlot{2, 3}).translated(0, 40)};
    const auto pressAndGo = [&](OrderSlot from, std::vector<juce::Point<float>> way, juce::Point<float> end) {
        rig.pressHolding(right, from);
        for (const auto point : way)
            rig.mouse.dragTo(point);
        rig.mouse.releaseAt(end);
        rig.deliverChanges();
        CHECK(rig.order() == "00/01 04/05 08");
        CHECK(rig.selected() == "2:2");
        CHECK_FALSE(rig.app.editor.canUndo());
    };
    for (const OrderSlot from : {OrderSlot{0, 1}, {2, 3}, {3, 3}}) { // A pattern, and two empty slots.
        CAPTURE(from.place);
        const auto start = rig.middleOf(from), elsewhere = rig.middleOf(OrderSlot{1, 2});
        pressAndGo(from, {elsewhere, start}, start);
    }
    for (const OrderSlot empty : {OrderSlot{2, 3}, {3, 3}}) {
        CAPTURE(empty.place);
        const auto start = rig.middleOf(empty), beside = rig.middleOf(OrderSlot{1, 3});
        pressAndGo(empty, {beside}, beside); // Until there is a box to select several, this does nothing.
        pressAndGo(empty, {}, beside);
        pressAndGo(empty, {start}, outside);
    }
    // Also behind the last column, where a click counts for the same place wherever it is.
    const auto behind = rig.middleOf(OrderSlot{3, 3}), further = rig.middleOf(OrderSlot{8, 3});
    pressAndGo({3, 3}, {further}, further);
    pressAndGo({3, 3}, {further, behind}, behind);
    pressAndGo({8, 3}, {}, behind);

    // A hand that shakes a little is no drag.
    rig.pressHolding(right, {0, 1});
    rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 1}).translated(3.0f, 0.0f));
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.order() == "00 04/05 08");
}

TEST_CASE("a right drag inside one empty slot is not a right click")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    const auto start = rig.middleOf(OrderSlot{2, 2});
    rig.pressHolding(right, {2, 2});
    rig.mouse.dragTo(start.translated(10.0f, 0.0f));
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.order() == "00/01 04/05 08");
    CHECK(rig.boxesInView() == rig.order());
    CHECK(rig.selected() == "2:2");
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK_FALSE(rig.app.editor.canRedo());
}

TEST_CASE("a right drag out of an empty slot and back again is not a right click")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    const auto start = rig.middleOf(OrderSlot{2, 2});
    const auto elsewhere = rig.middleOf(OrderSlot{1, 2});
    rig.pressHolding(right, {2, 2});
    rig.mouse.dragTo(elsewhere);
    rig.mouse.dragTo(start);
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.order() == "00/01 04/05 08");
    CHECK(rig.boxesInView() == rig.order());
    CHECK(rig.selected() == "2:2");
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK_FALSE(rig.app.editor.canRedo());
}

TEST_CASE("a right drag behind the last column is not a right click")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    const auto start = rig.middleOf(OrderSlot{3, 2});
    rig.pressHolding(right, {3, 2});
    rig.mouse.dragTo(start.translated(10.0f, 0.0f));
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.order() == "00/01 04/05 08");
    CHECK(rig.boxesInView() == rig.order());
    CHECK(rig.selected() == "2:2");
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK_FALSE(rig.app.editor.canRedo());
}

TEST_CASE("Ctrl-drag clones into an empty slot and dragging within it places nothing")
{
    const Columns columns{{0, 1}, {4, 5}, {8}};
    const OrderSlot empty{2, 2};
    {
        MouseRig rig(columns);
        rig.mouse.held = Mods{withCtrl};
        rig.mouse.press(rig.middleOf(empty));
        rig.mouse.dragTo(rig.middleOf(empty).translated(10.0f, 0.0f));
        rig.mouse.release();
        rig.mouse.held = Mods{left};
        rig.deliverChanges();
        CHECK(rig.order() == "00/01 04/05 08");
        CHECK_FALSE(rig.app.editor.canUndo());
    }
    {
        MouseRig rig(columns);
        rig.mouse.held = Mods{withCtrl};
        rig.mouse.press(rig.middleOf(empty));
        rig.mouse.release();
        rig.mouse.held = Mods{left};
        rig.deliverChanges();
        const bool clones = !Mods{withCtrl}.isCommandDown();
        CHECK(rig.order() == (clones ? "00/01 04/05 08/--/02" : "00/01 04/05 08"));
        CHECK(rig.app.editor.canUndo() == clones);
    }
    {
        MouseRig rig(columns);
        rig.mouse.held = Mods{withCtrl};
        rig.mouse.press(rig.middleOf(framed));
        rig.mouse.dragTo(rig.middleOf(empty));
        rig.mouse.release();
        rig.mouse.held = Mods{left};
        rig.deliverChanges();
        CHECK(rig.order() == "00/01 04/05 08/--/02");
        CHECK(rig.app.editor.canUndo());
    }
}

TEST_CASE("a still right click on an empty slot pastes, and so does one that slips up to four pixels")
{
    for (const float slip : {0.0f, 3.0f, 4.0f}) {
        CAPTURE(slip);
        MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
        const auto start = rig.middleOf(OrderSlot{2, 2});
        rig.pressHolding(right, {2, 2});
        if (slip > 0.0f)
            rig.mouse.dragTo(start.translated(slip, 0.0f));
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(rig.order() == "00/01 04/05 08/--/05");
        CHECK(rig.boxesInView() == rig.order());
        CHECK(rig.selected() == "3:3");
        CHECK(rig.app.editor.canUndo());
        rig.undo();
        CHECK(rig.order() == "00/01 04/05 08");
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("a right drag that begins to the left repeats even if it turns back")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    rig.pressHolding(right, framed);
    rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 0}));
    rig.mouse.releaseAt(rig.middleOf(OrderSlot{2, 0}));
    rig.deliverChanges();
    CHECK(rig.order() == "00/01 04/05 05");
    rig.undo();
    CHECK(rig.order() == "00/01 04/05 08");
}

TEST_CASE("middle-click skips the source and numbers, and middle-drag from empty does nothing")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    const auto pressAndGo = [&](juce::Point<float> from, juce::Point<float> to) {
        rig.mouse.held = Mods{middle};
        rig.mouse.press(from);
        rig.mouse.dragTo(to);
        rig.mouse.release();
        rig.mouse.held = Mods{left};
        rig.deliverChanges();
        CHECK(rig.boxesInView() == "00/01 04/05 08");
        CHECK(rig.order() == "00/01 04/05 08");
        CHECK(rig.selected() == "2:2");
        CHECK_FALSE(rig.app.editor.canUndo());
    };
    const auto pattern = rig.middleOf(OrderSlot{0, 1}), empty = rig.middleOf(OrderSlot{2, 2});
    const auto behind = rig.middleOf(OrderSlot{3, 0}), number = rig.middleOf(0);
    for (const auto start : {rig.middleOf(framed), number})
        for (const float shake : {0.0f, 3.0f})
            pressAndGo(start, start.translated(shake, 0));
    pressAndGo(empty, pattern);
    pressAndGo(behind, pattern);

    // Nor is it the first half of a click and another press.
    rig.click(middle, rig.middleOf(framed));
    rig.mouse.press(rig.middleOf(framed), 100);
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 3}));
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.order() == "00/01 04 08/--/--/05"); // Moved, because the button is on Move.
}

TEST_CASE("the button that began the press counts, and one that comes down after it changes nothing")
{
    struct Case {
        int first, second;
        const char* after;
    };
    const char *moved = "00/01 04 08/--/--/05", *copied = "00/01 04/05 08/--/--/02";
    const char* repeated = "00/01 04/05 08/--/--/05";
    for (const auto& [first, second, after] :
         {Case{left, middle, moved}, Case{left, right, moved}, Case{middle, left, copied}, Case{middle, right, copied},
          Case{right, left, repeated}, Case{right, middle, repeated}})
        for (const bool firstGoesUpFirst : {true, false}) {
            CAPTURE(first);
            CAPTURE(second);
            CAPTURE(firstGoesUpFirst);
            MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
            rig.pressHolding(first, framed);
            rig.mouse.held = Mods{first | second};
            rig.mouse.dragTo(rig.middleOf(OrderSlot{1, 2}));
            rig.mouse.held = Mods{firstGoesUpFirst ? second : first};
            rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 3}));
            rig.mouse.release(); // JUCE says so once all buttons are up.
            rig.deliverChanges();
            CHECK(rig.order() == after);
        }
}

TEST_CASE("the song scrolls with the wheel, but not while the wheel is pressed")
{
    PageRig rig(Columns(60, {0}));
    REQUIRE(rig.stripOnPage.isInView(0));
    const juce::MouseWheelDetails notch{
        .deltaX = 0, .deltaY = -60.0f / 256.0f, .isReversed = false, .isSmooth = false, .isInertial = false};
    const auto pointer = test::pointInStrip({6, 0});
    rig.window.button = Mods{middle};
    rig.window.pressAt(rig.stripOnPage, pointer, 20000);
    rig.window.turnWheelDuringPressAt(rig.stripOnPage, pointer, notch, 20100);
    CHECK(rig.stripOnPage.isInView(0));
    rig.window.releaseAt(rig.stripOnPage, pointer, 20200);
    rig.window.button = Mods{left};
    rig.window.turnWheelAt(rig.stripOnPage, pointer, notch, 22000);
    CHECK_FALSE(rig.stripOnPage.isInView(0));
}

TEST_CASE("Escape ends a drag and takes back a press, and nothing changes")
{
    for (const int held : {left, withCtrl, middle, right})
        for (const bool isDragged : {true, false}) {
            CAPTURE(held);
            CAPTURE(isDragged);
            MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
            const auto escape = KeyPress{KeyPress::escapeKey, Mods{held}.withoutMouseButtons(), 0};
            rig.pressHolding(held, {0, 1});
            if (isDragged)
                rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 2}));
            rig.type(escape);
            CHECK(rig.boxesInView() == "00/01 04/05 08");
            rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 3}));
            CHECK(rig.boxesInView() == "00/01 04/05 08");
            rig.mouse.release();
            rig.deliverChanges();
            CHECK(rig.order() == "00/01 04/05 08");
            CHECK(rig.selected() == "2:2");
            CHECK_FALSE(rig.app.editor.canUndo());
            CHECK_FALSE(rig.strip.keyPressed(escape, &rig.area)); // It is for others again.
        }
}

TEST_CASE("in the whole page, Escape reaches the drag, and the right button the slot")
{
    PageRig rig(Columns{{0, 1}, {4, 5}, {8}});
    rig.click(left, {1, 1});
    REQUIRE(rig.selected() == "2:2");
    rig.click(right, {2, 1});
    CHECK(rig.order() == "00/01 04/05 08/05");
    rig.drag(withCtrl, {0, 0}, {2, 2}, KeyPress::escapeKey);
    CHECK(rig.order() == "00/01 04/05 08/05");
    rig.drag(withCtrl, {0, 0}, {2, 2});
    CHECK(rig.order() == "00/01 04/05 08/05/02");
}

TEST_CASE("Escape ends a drag beside the open mixer, which stays open and gets the next Escape")
{
    PageRig rig(Columns{{0, 1}, {4, 5}, {8}});
    auto* button = firstIn<MixerButton>(rig.page);
    REQUIRE(button != nullptr);
    rig.click(*button, button->getLocalBounds().toFloat().getCentre());
    REQUIRE(firstIn<MixerPanel>(rig.page) != nullptr);
    REQUIRE(firstIn<LargePanel>(rig.page)->hasKeyboardFocus(true));

    for (const int held : {left, withCtrl}) {
        CAPTURE(held);
        rig.drag(held, {0, 0}, {2, 2}, KeyPress::escapeKey);
        CHECK(rig.order() == "00/01 04/05 08");
        CHECK(firstIn<MixerPanel>(rig.page) != nullptr);
    }
    rig.type(KeyPress::escapeKey);
    CHECK(firstIn<MixerPanel>(rig.page) == nullptr);
    rig.drag(left, {0, 0}, {2, 2});
    CHECK(rig.order() == "--/01 04/05 08/--/00");
}

TEST_CASE("Escape ends a drag wherever Tab has taken the focus meanwhile")
{
    PageRig rig(Columns{{0, 1}, {4, 5}, {8}});
    auto* button = firstIn<MixerButton>(rig.page);
    REQUIRE(button != nullptr);
    rig.click(*button, button->getLocalBounds().toFloat().getCentre());
    auto* fader = firstIn<juce::Slider>(*firstIn<mixer::MixerBoard>(rig.page));
    REQUIRE(fader != nullptr);
    fader->grabKeyboardFocus();
    rig.deliverAll();

    for (const int held : {left, withCtrl, middle}) {
        CAPTURE(held);
        auto* focusedBefore = juce::Component::getCurrentlyFocusedComponent();
        rig.window.button = Mods{held};
        rig.window.pressAt(rig.stripOnPage, test::pointInStrip({0, 0}), rig.time += 2000);
        rig.window.dragTo(rig.stripOnPage, test::pointInStrip({2, 2}), rig.time += 50);
        rig.type(KeyPress::tabKey);
        REQUIRE(juce::Component::getCurrentlyFocusedComponent() != focusedBefore);
        rig.type(KeyPress::escapeKey);
        rig.window.releaseAt(rig.stripOnPage, test::pointInStrip({2, 2}), rig.time += 50);
        rig.deliverAll();
        CHECK(rig.order() == "00/01 04/05 08");
        CHECK(firstIn<MixerPanel>(rig.page) != nullptr);
    }
    rig.window.button = Mods{left};
}

TEST_CASE("what the Move/Copy button says when the drag begins decides, and nothing later")
{
    for (const auto atFirst : {DragAction::move, DragAction::copy}) {
        CAPTURE(static_cast<int>(atFirst));
        MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
        rig.app.workspace.setDragAction(atFirst);
        rig.pressHolding(left, framed);
        rig.mouse.dragTo(rig.middleOf(framed).translated(6.0f, 0.0f));
        rig.app.workspace.setDragAction(atFirst == DragAction::move ? DragAction::copy : DragAction::move);
        rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 3}));
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(rig.order() == (atFirst == DragAction::move ? "00/01 04 08/--/--/05" : "00/01 04/05 08/--/--/02"));
    }
}

TEST_CASE("only a plain press on the same pattern, right after a click on it, is a second press")
{
    const int limit = juce::MouseEvent::getDoubleClickTimeout();
    struct Case {
        std::string what;
        std::function<void(MouseRig&)> pressIt;
        bool copies;
        bool selects = false;
    };
    const auto pressAfter = [](int milliseconds) {
        return [=](MouseRig& rig) {
            rig.tap(framed);
            rig.mouse.press(rig.middleOf(framed), milliseconds);
        };
    };
    const std::vector<Case> cases{
        {"right away", pressAfter(100), true},
        {"as late as a double click may be", pressAfter(limit), true},
        {"later", pressAfter(limit + 1), false},
        {"for the third time",
         [](auto& rig) {
             rig.tap(framed);
             rig.click(left, rig.middleOf(framed), 100);
             rig.mouse.press(rig.middleOf(framed), 100);
         },
         true},
        {"after a click on another pattern",
         [](auto& rig) {
             rig.tap(OrderSlot{0, 1});
             rig.mouse.press(rig.middleOf(framed), 100);
         },
         false},
        {"after a click on it and one on another pattern",
         [](auto& rig) {
             rig.tap(framed);
             rig.click(left, rig.middleOf(OrderSlot{0, 1}), 100);
             rig.mouse.press(rig.middleOf(framed), 100);
         },
         false},
        {"after a drag that came back",
         [](auto& rig) {
             rig.mouse.press(rig.middleOf(framed));
             rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 3}));
             rig.mouse.dragTo(rig.middleOf(framed));
             rig.mouse.release();
             rig.mouse.press(rig.middleOf(framed), 100);
         },
         false},
        {"after a press that Escape took back",
         [](auto& rig) {
             rig.mouse.press(rig.middleOf(framed));
             rig.type(KeyPress{KeyPress::escapeKey});
             rig.mouse.release();
             rig.mouse.press(rig.middleOf(framed), 100);
         },
         false},
        {"after another pattern came into the slot",
         [](auto& rig) {
             rig.tap(framed);
             rig.press("Higher pattern number");
             rig.undo();
             rig.mouse.press(rig.middleOf(framed), 100);
         },
         false},
        {"with Shift",
         [](auto& rig) {
             rig.tap(framed);
             rig.mouse.held = Mods{left | Mods::shiftModifier};
             rig.mouse.press(rig.middleOf(framed), 100);
         },
         false, true},
    };
    for (const auto& [what, pressIt, copies, selects] : cases) {
        CAPTURE(what);
        MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
        pressIt(rig);
        rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 3}));
        rig.mouse.release();
        rig.deliverChanges();
        const auto* const expected = copies    ? "00/01 04/05 08/--/--/02"
                                     : selects ? "00/01 04/05 08"
                                               : "00/01 04 08/--/--/05";
        CHECK(rig.order() == expected);
    }
}

TEST_CASE("a click somewhere else on the page between the two presses ends the pair, so the drag moves the pattern")
{
    for (const bool clicksElsewhere : {false, true}) {
        CAPTURE(clicksElsewhere);
        PageRig rig(Columns{{0, 1}, {4, 5}, {8}});
        const auto pattern = test::pointInStrip({1, 1}), to = test::pointInStrip({2, 3});
        const juce::Point beside{5.0f, pattern.y}; // On the names of the rows
        rig.window.clickAt(rig.stripOnPage, pattern, rig.time += 2000);
        if (clicksElsewhere)
            rig.window.clickAt(rig.stripOnPage, beside, rig.time += 100);
        rig.window.pressAt(rig.stripOnPage, pattern, rig.time += 100);
        rig.window.dragTo(rig.stripOnPage, to, rig.time += 50);
        rig.window.releaseAt(rig.stripOnPage, to, rig.time += 50);
        rig.deliverAll();
        CHECK(rig.order() == (clicksElsewhere ? "00/01 04 08/--/--/05" : "00/01 04/05 08/--/--/02"));
    }
}

TEST_CASE("a right click copies the pattern that had the frame when the button went down")
{
    MouseRig rig(Columns{{4, 5}, {6, 7}, {8}});
    rig.tap(OrderSlot{0, 1});
    rig.app.workspace.togglePlay();
    rig.runSteps(stepCount - 1);
    rig.pressHolding(right, {2, 2});
    rig.runSteps(2); // The frame goes on with the music.
    REQUIRE(rig.selected() == "2:2");
    rig.mouse.release();
    rig.deliverChanges();
    REQUIRE(rig.order() == "04/05 06/07 08/--/05");
    CHECK(rig.patternAt({2, 2}).slots == rig.patternAt({0, 1}).slots);
    rig.rightClick({2, 3}); // The next one copies what has the frame now.
    REQUIRE(rig.order() == "04/05 06/07 08/--/05/05");
    CHECK(rig.patternAt({2, 3}).slots == rig.patternAt({2, 2}).slots);
}

TEST_CASE("a copy that is dropped beside a group is what DELETE takes out next, and one inside leaves it the group")
{
    const Situation withGroup{"with a group", false, false, true};
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}}, withGroup);
    REQUIRE(rig.deleteSays() == "DELETE 1-2");
    rig.rightClick({2, 1});
    rig.rightClick({0, 2});
    CHECK(rig.deleteSays() == "DELETE 1-2");
    rig.dragHolding(withCtrl, framed, OrderSlot{0, 3});
    CHECK(rig.deleteSays() == "DELETE 1-2");
    rig.dragHolding(withCtrl, framed, OrderSlot{2, 3});
    CHECK(rig.deleteSays() == "DELETE");
    const auto before = rig.order();
    rig.press("Delete");
    CHECK(rig.order() != before);
    CHECK(rig.app.editor.song().order.size() == 3);
    CHECK_FALSE(rig.app.editor.song().order.at(2).at(3));
}

TEST_CASE("at the limits of a song nothing changes, and the message says why")
{
    SUBCASE("500 columns")
    {
        Columns columns(mostOrderEntries, {0});
        columns.at(1) = {4, 5};
        MouseRig rig(columns);
        const auto before = rig.app.editor.snapshot();
        for (int page = 0; page < 40; ++page)
            rig.strip.turnPage(1);
        rig.rightClick({mostOrderEntries, 2});
        CHECK(rig.ear.last.contains("500"));
        const int last = mostOrderEntries - 1;
        const auto dropAt = [&](juce::Point<float> point, bool lands) {
            rig.ear.last.clear();
            rig.pressHolding(withCtrl, {last, 0});
            rig.mouse.dragTo(point);
            CHECK(rig.marked().has_value() == lands); // It shows no place where a drop would be refused.
            for (const int place : {last - 1, last, last + 1})
                for (int row = 1; row < rowCount; ++row)
                    CHECK(rig.slotInView({place, row}).isGap == (lands && place == last - 1 && row == 1));
            rig.mouse.release();
            rig.deliverChanges();
            CHECK(rig.ear.last == (lands ? "" : "A song can have 500 columns at most."));
            CHECK((rig.app.editor.snapshot() == before) == !lands);
        };
        dropAt(rig.middleOf(OrderSlot{last + 1, 1}), false);
        dropAt(rig.between(last - 1, 1), false);
        dropAt(rig.between(last, 0), false);
        rig.rightClick({last, 2}); // There is still room inside.
        CHECK(rig.app.editor.snapshot() != before);
        rig.undo();
        dropAt(rig.middleOf(OrderSlot{last - 1, 1}), true);
    }
    SUBCASE("1,000 patterns")
    {
        Columns columns;
        for (int number = 0; number < mostPatterns; number += 3)
            columns.push_back({number, (number + 1) % mostPatterns, (number + 2) % mostPatterns});
        MouseRig rig(columns);
        const auto before = rig.app.editor.snapshot();
        rig.penClick({0, 3});
        CHECK(rig.ear.last == "A song can have 1000 patterns at most.");
        for (const auto to : {rig.middleOf(OrderSlot{0, 0}), rig.between(1, 0)}) {
            rig.ear.last.clear();
            rig.pressHolding(withCtrl, framed);
            rig.mouse.dragTo(to);
            CHECK_FALSE(rig.marked());
            rig.mouse.release();
            rig.deliverChanges();
            CHECK(rig.ear.last == "A song can have 1000 patterns at most.");
        }
        CHECK(rig.app.editor.snapshot() == before);
    }
}

TEST_CASE("the numbers above the columns know no right click and no middle click, and Ctrl copies no column")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    rig.click(right, rig.middleOf(0));
    CHECK(rig.selected() == "2:2");
    rig.click(middle, rig.middleOf(0));
    CHECK(rig.selected() == "2:2");
    rig.click(withCtrl, rig.middleOf(0));
    CHECK(rig.selected() == "1");
    rig.mouse.held = Mods{withCtrl};
    rig.drag(0, 2);
    CHECK(rig.order() == "04/05 08 00/01");
}

TEST_CASE("a finger that holds a pattern copies it when the button says so, and a swipe still scrolls")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    rig.strip.isFinger = [](const juce::MouseEvent&) { return true; };
    rig.app.workspace.setDragAction(DragAction::copy);
    rig.mouse.press(rig.middleOf(framed));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 3}));
    rig.mouse.release();
    CHECK(rig.order() == "00/01 04/05 08");
    rig.mouse.press(rig.middleOf(framed));
    rig.mouse.hold(320);
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 3}));
    rig.mouse.release();
    CHECK(rig.order() == "00/01 04/05 08/--/--/02");
}

TEST_CASE("the mouse changes nothing in the song while a finger holds the grid of notes, or when it has just changed")
{
    MouseRig rig(Columns{{0, 1}, {4, 5}, {8}});
    SUBCASE("a finger holds the grid")
    {
        rig.app.workspace.setDragging(true);
        rig.rightClick({0, 1});
        rig.rightClick({0, 2});
        rig.dragHolding(withCtrl, framed, OrderSlot{2, 2});
        rig.app.workspace.setDragging(false);
    }
    SUBCASE("the strip has not heard of an edit yet")
    {
        rig.rightClick({0, 2});
        REQUIRE(rig.order() == "00/01/05 04/05 08");
        rig.pressHolding(right, {0, 1});
        rig.app.workspace.undo();
        rig.mouse.release();
        rig.deliverChanges();
    }
    CHECK(rig.order() == "00/01 04/05 08");
}

TEST_CASE("mouse right click removes one use before repeating the selected pattern into the gap")
{
    for (const bool empty : {false, true}) {
        MouseRig rig({{0, 3}, {1, 2}, {4, 3}});
        const OrderSlot target{2, 1};
        const OrderSlot source{1, empty ? 2 : 1};
        rig.tap(source);
        const auto before = rig.order();
        rig.rightClick(target);
        CHECK(rig.order() == "00/03 01/02 04");
        CHECK(rig.app.workspace.selectedSlot() == source);
        rig.rightClick(target, 100);
        if (!empty) {
            CHECK(rig.order() == "00/03 01/02 04/02");
            rig.undo();
        }
        CHECK(rig.order() == "00/03 01/02 04");
        rig.undo();
        CHECK(rig.order() == before);
    }
}

TEST_CASE("mouse right click keeps the source when a preceding column disappears")
{
    MouseRig rig({{-1, 3}, {1}, {2, 4}, {3}});
    rig.tap(OrderSlot{2, 1});
    rig.rightClick({0, 1});
    CHECK(rig.order() == "01 02/04 03");
    CHECK(rig.selected() == "2:2");
    rig.rightClick({0, 1}, 100);
    CHECK(rig.order() == "01/04 02/04 03");
    rig.undo();
    CHECK(rig.order() == "01 02/04 03");
    rig.undo();
    CHECK(rig.order() == "--/03 01 02/04 03");
}

TEST_CASE("a sideways second press paints linked repeats of the previously selected pattern")
{
    for (const bool cancel : {false, true}) {
        MouseRig rig({{0}, {1, 2}, {3}, {4, 5}, {6}});
        const auto before = rig.order();
        rig.tap(framed);
        rig.mouse.press(rig.middleOf(framed), 100);
        rig.mouse.dragTo(rig.middleOf(OrderSlot{4, 1}));
        CHECK(rig.order() == before);
        if (cancel)
            rig.type(KeyPress{KeyPress::escapeKey});
        rig.mouse.release();
        rig.deliverChanges();
        if (!cancel) {
            CHECK(rig.order() == "00 01/02 03/02 04/02 06/02");
            rig.app.workspace.undo();
        }
        CHECK(rig.order() == before);
    }

    MouseRig unselected({{0}, {1, 2}, {3, 4}, {5}, {6}});
    const OrderSlot other{2, 1};
    unselected.tap(other);
    unselected.mouse.press(unselected.middleOf(other), 100);
    unselected.mouse.dragTo(unselected.middleOf(OrderSlot{4, 1}));
    unselected.mouse.release();
    CHECK_FALSE(unselected.app.editor.song().order[3].at(1));
}

TEST_CASE("a sideways second press erases only the unselected pattern row on release")
{
    for (const bool cancel : {false, true}) {
        MouseRig rig({{0}, {1, 2}, {3}, {4, 5}, {6}, {3}});
        const auto before = rig.app.editor.song();
        const OrderSlot source{4, 0};
        rig.tap(source);
        rig.mouse.press(rig.middleOf(source), 100);
        rig.mouse.dragTo(rig.middleOf(OrderSlot{1, 0}));
        CHECK(rig.app.editor.song() == before);
        if (cancel)
            rig.type(KeyPress{KeyPress::escapeKey});
        rig.mouse.release();
        rig.deliverChanges();
        if (!cancel) {
            CHECK(rig.order() == "00 --/02 --/05 03");
            CHECK(rig.app.editor.song().patterns == before.patterns);
            rig.app.workspace.undo();
        }
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("a sideways third press paints the pattern selected by the first click")
{
    MouseRig rig({{0}, {1, 2}, {3}, {4, 5}, {6}});
    const auto before = rig.app.editor.song();
    const auto source = rig.middleOf(OrderSlot{2, 0});
    rig.click(left, source);
    rig.click(left, source, 100);
    rig.mouse.press(source, 100);
    rig.mouse.dragTo(rig.middleOf(OrderSlot{4, 0}));
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.order() == "00 01/02 03 03/05 03");
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == before);
}
