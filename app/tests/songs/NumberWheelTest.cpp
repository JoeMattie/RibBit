// The mouse wheel over column numbers and patterns.

#include "SongRig.h"

#include "core/edit/SongCommands.h"

using namespace iconsequence;
using test::ColumnNumbers;
using test::SongRig;
using Columns = std::vector<ColumnNumbers>;
using Mods = juce::ModifierKeys;

namespace {
constexpr float notch = 60.0f / 256.0f;
constexpr int none = -1;

Columns longSong(int count = 40)
{
    Columns columns;
    for (int number = 0; number < count; ++number)
        columns.push_back({number});
    return columns;
}

struct WheelRig : SongRig {
    explicit WheelRig(const Columns& columns = longSong()) : SongRig(columns) {}

    // A positive one goes to the right, as it scrolls. The next movement comes this much later.
    void turn(float notchesToTheRight, int millisecondsLater = 16)
    {
        report({0, -notchesToTheRight}, millisecondsLater);
    }
    void report(juce::Point<float> notches, int millisecondsLater = 16, bool isInertial = false)
    {
        clock += millisecondsLater;
        auto& columns = *strip.getComponentAt(pointer);
        using Source = juce::MouseInputSource;
        const auto point = columns.getLocalPoint(&strip, pointer);
        const juce::MouseEvent event{juce::Desktop::getInstance().getMainMouseSource(),
                                     point,
                                     held,
                                     Source::defaultPressure,
                                     Source::defaultOrientation,
                                     Source::defaultRotation,
                                     Source::defaultTiltX,
                                     Source::defaultTiltY,
                                     &columns,
                                     &columns,
                                     juce::Time{clock},
                                     point,
                                     juce::Time{clock},
                                     1,
                                     false};
        columns.mouseWheelMove(event, {.deltaX = notches.x * notch,
                                       .deltaY = notches.y * notch,
                                       .isReversed = false,
                                       .isSmooth = isSmooth,
                                       .isInertial = isInertial});
    }
    void letWheelRest() // And the music go on for a step, so that it can follow.
    {
        for (int wait = 0; wait < 10; ++wait) // Each one lets a timer that repeats go on, or it holds up the others.
            waitForTimers(20);
        runSteps(1);
    }
    void play(int steps)
    {
        app.workspace.togglePlay();
        runSteps(steps);
    }
    int heard() const { return app.workspace.playhead().place.value_or(none); }
    int position() { return test::find<juce::Viewport>(strip, "").getViewPositionX(); }

    juce::Point<float> onNumbers = middleOf(3), onPatterns = middleOf(OrderSlot{3, 1});
    juce::Point<float> pointer = onNumbers;
    Mods held{};
    bool isSmooth = true; // As a trackpad. Then the size counts on every computer.
    juce::int64 clock = 100000;
};
} // namespace

TEST_CASE("the wheel over the numbers goes from column to column, and over the patterns it scrolls")
{
    for (const bool isTrackpad : {true, false}) {
        CAPTURE(isTrackpad);
        WheelRig rig;
        rig.isSmooth = isTrackpad;
        const auto order = rig.order();
        rig.turn(1);
        CHECK(rig.selected() == "2");
        CHECK(rig.selectedInView() == "2");
        rig.turn(1);
        rig.turn(1);
        CHECK(rig.selected() == "4");
        CHECK(rig.position() == 0);
        rig.turn(-1);
        CHECK(rig.selected() == "3");

        rig.pointer = rig.onPatterns;
        rig.turn(1, 1000);
        CHECK(rig.selected() == "3");
        CHECK(rig.position() > 0);
        CHECK(rig.order() == order);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("the wheel over the numbers keeps the selected row, also where nothing plays, or the whole column")
{
    WheelRig rig({{0, 1}, {2}, {3, 4}, {5, 6}});
    rig.tap(OrderSlot{0, 1});
    for (const auto* expected : {"2:2", "3:2", "4:2"}) {
        rig.turn(1);
        CHECK(rig.selected() == expected);
        CHECK(rig.selectedInView() == expected);
    }
    rig.tap(3);
    rig.turn(-1);
    CHECK(rig.selected() == "3");
}

TEST_CASE("the small movements of a trackpad add up to one column, and its rolling on does nothing")
{
    WheelRig rig;
    for (int movement = 1; movement <= 40; ++movement) {
        rig.turn(0.1f);
        CAPTURE(movement);
        CHECK(rig.shown() == doctest::Approx(movement / 10).epsilon(0.01));
    }
    for (int movement = 0; movement < 30; ++movement)
        rig.report({0, -1}, 16, true);
    CHECK(rig.shown() == 4);
    CHECK(rig.position() == 0);
    rig.report({0, -3}, 1000); // One movement that is worth several notches
    CHECK(rig.shown() == 7);
}

TEST_CASE("the wheel stops at the first and the last column, and turning back counts at once")
{
    WheelRig rig({{0}, {1}, {2}});
    rig.turn(-5);
    CHECK(rig.shown() == 0);
    rig.turn(1);
    CHECK(rig.shown() == 1);
    rig.turn(7);
    CHECK(rig.shown() == 2);
    rig.turn(-1);
    CHECK(rig.shown() == 1);
}

TEST_CASE("sideways and with Shift the wheel does the same over the numbers, and with other keys nothing")
{
    WheelRig rig;
    rig.report({-1, 0});
    CHECK(rig.shown() == 1);
    rig.report({-1, 0.3f}); // The larger of the two counts.
    CHECK(rig.shown() == 2);
    rig.held = Mods{Mods::shiftModifier};
    rig.turn(1);
    rig.report({1, 0});
    rig.report({-1, 0});
    CHECK(rig.shown() == 3);
    for (const int key : {int{Mods::ctrlModifier}, int{Mods::altModifier}, int{Mods::commandModifier}}) {
        rig.held = Mods{key};
        rig.turn(1);
        CHECK(rig.shown() == 3);
        CHECK(rig.position() == 0);
    }
}

TEST_CASE("a turn of the wheel stays with what it began on until the wheel rests")
{
    WheelRig rig;
    rig.turn(1);
    rig.pointer = rig.onPatterns; // The hand slips.
    rig.turn(1, 140);
    CHECK(rig.shown() == 2);
    CHECK(rig.position() == 0);
    rig.turn(1, 160);
    CHECK(rig.shown() == 2);
    const int position = rig.position();
    CHECK(position > 0);
    rig.pointer = rig.onNumbers;
    rig.turn(1, 140);
    CHECK(rig.shown() == 2);
    CHECK(rig.position() > position);
    rig.turn(1, 160);
    CHECK(rig.shown() == 3);
}

TEST_CASE("the border between the numbers and the patterns has no gap")
{
    const float border = static_cast<float>(songs::NumberBox::height);
    for (const float y : {0.0f, border - 0.1f, border, border + 1}) {
        CAPTURE(y);
        WheelRig rig;
        rig.pointer.y = y;
        rig.turn(1);
        CHECK(rig.shown() == (y < border ? 1 : 0));
        CHECK((rig.position() == 0) == (y < border));
    }
}

TEST_CASE("the wheel over the numbers scrolls just so far that all of the column is in view")
{
    WheelRig rig;
    int last = 0;
    while (rig.strip.isInView(last + 1))
        ++last;
    rig.tap(last);
    CHECK(rig.position() == 0);
    rig.turn(1);
    CHECK(rig.shown() == last + 1);
    CHECK(rig.strip.isInView(last + 1));
    CHECK(rig.position() > 0);
    for (int i = 0; i < 200; ++i) {
        rig.turn(1);
        REQUIRE(rig.strip.isInView(rig.shown()));
    }
    CHECK(rig.shown() == 39);
    rig.pointer = rig.onPatterns;
    for (int i = 0; i < 200; ++i)
        rig.turn(-1, i == 0 ? 1000 : 16);
    REQUIRE(rig.position() == 0);
    rig.pointer = rig.onNumbers;
    rig.turn(-1, 1000); // From a column that is out of view
    CHECK(rig.shown() == 38);
    CHECK(rig.strip.isInView(38));
}

TEST_CASE("a cut off column that plays comes into view when the wheel goes to it")
{
    WheelRig rig;
    rig.play(1);
    rig.tap(OrderSlot{1, 1}); // An empty slot, so the music stays.
    rig.pointer = rig.onPatterns;
    rig.turn(0.2f);
    REQUIRE_FALSE(rig.strip.isInView(0));
    rig.pointer = rig.onNumbers;
    rig.turn(-1, 1000);
    CHECK(rig.shown() == 0);
    CHECK(rig.strip.isInView(0));
}

TEST_CASE("the frame goes at once with the wheel, and the music follows when it rests, at the end of the step")
{
    for (const bool loops : {false, true}) {
        CAPTURE(loops);
        WheelRig rig;
        rig.app.workspace.setLooping(loops);
        rig.play(5);
        const int step = rig.app.workspace.playhead().step;
        for (int column = 1; column <= 6; ++column) {
            rig.turn(1);
            rig.runSteps(1);
            CHECK(rig.shown() == column);
            CHECK(rig.heard() == 0); // None of those on the way is heard.
        }
        rig.letWheelRest();
        CHECK(rig.heard() == 6);
        CHECK(rig.app.workspace.playhead().step == step + 7);
        CHECK(rig.shown() == 6);
        rig.runSteps(stepCount);
        CHECK(rig.heard() == (loops ? 6 : 7));
        CHECK(rig.shown() == rig.heard());
    }
}

TEST_CASE("the music waits as long as the wheel moves, also while that does not reach the next column")
{
    WheelRig rig;
    rig.play(3);
    rig.turn(1);
    for (int movement = 0; movement < 15; ++movement) { // Together twice as long as the wheel has to rest
        rig.turn(0.05f);
        rig.waitForTimers(20);
    }
    rig.runSteps(2);
    CHECK(rig.shown() == 1);
    CHECK(rig.heard() == 0);
    rig.letWheelRest();
    CHECK(rig.heard() == 1);
}

TEST_CASE("when the column that plays ends while the wheel turns, the one with the frame comes next")
{
    for (const bool loops : {false, true}) {
        CAPTURE(loops);
        WheelRig rig;
        rig.app.workspace.setLooping(loops);
        rig.play(stepCount - 2);
        for (int column = 1; column <= 4; ++column)
            rig.turn(1);
        REQUIRE(rig.heard() == 0);
        rig.runSteps(4);
        CHECK(rig.heard() == 4);
        CHECK(rig.app.workspace.playhead().step < 4); // From its beginning
        CHECK(rig.shown() == 4);

        rig.turn(3); // The turn goes on from where it is.
        rig.runSteps(2);
        CHECK(rig.shown() == 7);
        CHECK(rig.heard() == 4);
        rig.letWheelRest();
        CHECK(rig.heard() == 7);
        CHECK(rig.shown() == 7);
        rig.runSteps(stepCount);
        CHECK(rig.heard() == (loops ? 7 : 8));
    }
}

TEST_CASE("a column that cannot play does not stop the music while the wheel passes it")
{
    for (const bool loops : {false, true}) {
        CAPTURE(loops);
        auto song = test::songWithColumns(longSong(6));
        song.findPattern(test::numbered(1))->at({0, 0}) = PatternBreak{};
        WheelRig rig(longSong(6));
        rig.open(song);
        rig.app.workspace.setLooping(loops);
        rig.play(stepCount - 2);
        rig.turn(1);
        rig.runSteps(4);
        CHECK(rig.app.workspace.isPlaying());
        CHECK(rig.heard() == 0); // Once more
        CHECK(rig.app.workspace.playhead().step < 4);
        CHECK(rig.shown() == 1);
        rig.turn(1);
        rig.letWheelRest();
        CHECK(rig.heard() == 2);
        CHECK(rig.shown() == 2);
    }
}

TEST_CASE("the music follows the wheel to an empty slot too, and then the frame goes on with it")
{
    WheelRig rig({{0, 1}, {2}, {3}, {4, 5}});
    rig.tap(OrderSlot{0, 1});
    rig.play(3);
    rig.turn(2);
    CHECK(rig.selected() == "3:2");
    rig.letWheelRest();
    CHECK(rig.heard() == 2);
    CHECK(rig.selected() == "3:2");
    CHECK_FALSE(rig.app.workspace.staysAtSlot());
    rig.runSteps(stepCount);
    CHECK(rig.heard() == 3);
    CHECK(rig.selected() == "4:2");
}

TEST_CASE("what the person does before the wheel has rested takes the place of where it goes")
{
    WheelRig rig({{0, 1}, {2}, {3}, {4, 5}, {6}, {7}});
    rig.play(3);
    rig.turn(3);
    SUBCASE("a tap on another column")
    {
        rig.tap(1);
        rig.runSteps(1);
        CHECK(rig.heard() == 1);
        rig.letWheelRest();
        CHECK(rig.heard() == 1);
        CHECK(rig.shown() == 1);
    }
    SUBCASE("a tap on an empty slot of the same column, where the screen stays")
    {
        rig.tap(OrderSlot{3, 2});
        rig.letWheelRest();
        CHECK(rig.heard() == 0);
        CHECK(rig.selected() == "4:3");
        rig.runSteps(stepCount);
        CHECK(rig.heard() == 1);
        CHECK(rig.selected() == "4:3");
    }
    SUBCASE("Stop")
    {
        rig.app.workspace.togglePlay();
        rig.letWheelRest();
        CHECK_FALSE(rig.app.workspace.isPlaying());
        CHECK(rig.shown() == 3);
        rig.app.workspace.togglePlay();
        rig.runSteps(stepCount + 1);
        CHECK(rig.heard() == 4); // Nothing of the wheel is left.
    }
    SUBCASE("To start")
    {
        rig.app.workspace.backToStart();
        rig.runSteps(1);
        CHECK(rig.heard() == 0);
        rig.letWheelRest();
        CHECK(rig.heard() == 0);
        CHECK(rig.shown() == 0);
    }
}

TEST_CASE("a selected group ends when the wheel leaves it, and inside it stays")
{
    WheelRig rig(longSong(8));
    rig.selectGroup(1, 3);
    rig.tap(2);
    rig.app.workspace.setLooping(true);
    rig.play(1);
    rig.turn(1);
    CHECK(rig.app.workspace.group() == PlaceRange{1, 3});
    rig.letWheelRest();
    CHECK(rig.heard() == 3);
    rig.runSteps(stepCount);
    CHECK(rig.heard() == 1); // Loop goes on repeating the group.
    rig.turn(-1);
    CHECK_FALSE(rig.app.workspace.group());
    CHECK(rig.shown() == 0);
    rig.letWheelRest();
    rig.runSteps(stepCount);
    CHECK(rig.heard() == 0);
}

TEST_CASE("while GROUP waits for a column, the wheel moves the frame and chooses nothing")
{
    WheelRig rig(longSong(8));
    const auto& group = test::find(rig.area, "Group");
    rig.press("Group");
    rig.turn(2);
    CHECK(rig.shown() == 2);
    CHECK(group.getButtonText() == "Tap the first");
    rig.tap(4);
    rig.turn(1);
    CHECK(rig.shown() == 3);
    CHECK(group.getButtonText() == "Tap the last");
    rig.tap(6);
    CHECK(rig.app.workspace.group() == PlaceRange{4, 6});
}

TEST_CASE("the wheel over the numbers waits for Clone and Select, and during a drag it scrolls")
{
    WheelRig rig;
    SUBCASE("Clone") { rig.app.workspace.pressClone(); }
    SUBCASE("Select") { rig.app.workspace.pressSelect(); }
    if (rig.app.workspace.isHalfDone()) {
        rig.turn(3);
        CHECK(rig.shown() == 0);
        CHECK(rig.position() == 0);
        rig.pointer = rig.onPatterns;
        rig.turn(20, 1000);
        const int position = rig.position();
        REQUIRE_FALSE(rig.strip.isInView(0));
        rig.pointer = rig.onNumbers;
        rig.turn(1, 1000);
        CHECK(rig.position() == position); // The frame is out of view, and stays there.
        CHECK(rig.shown() == 0);
        CHECK(rig.app.workspace.isHalfDone());
    }
    SUBCASE("a drag of a column")
    {
        rig.mouse.press(rig.middleOf(4));
        rig.mouse.dragTo(rig.middleOf(5));
        rig.held = Mods{Mods::leftButtonModifier};
        rig.turn(2);
        CHECK(rig.shown() == 0);
        CHECK(rig.position() > 0);
        rig.mouse.release();
    }
    SUBCASE("the middle button")
    {
        rig.held = Mods{Mods::middleButtonModifier};
        rig.turn(2);
        CHECK(rig.shown() == 0);
        CHECK(rig.position() == 0);
    }
}

TEST_CASE("a change of the song while the wheel turns keeps the way to the same column")
{
    WheelRig rig(longSong(8));
    rig.play(3);
    rig.turn(3);
    const auto framed = rig.app.workspace.shownColumn().identity;
    rig.app.workspace.change(removeFromOrder(1, 1));
    rig.deliverChanges();
    rig.letWheelRest();
    CHECK(identityAt(rig.app.editor.song().order, rig.heard()) == framed);
}

TEST_CASE("the wheel changes only the sole selected pattern under the pointer and undoes a turn together")
{
    WheelRig rig;
    const OrderSlot slot{3, 0};
    rig.tap(slot);
    rig.pointer = rig.middleOf(slot);
    const auto before = rig.order();
    rig.turn(-1);
    rig.report({0, 2}, 16, true);
    CHECK(rig.slotInView(slot).number == 4);
    rig.turn(-1);
    CHECK(rig.slotInView(slot).number == 5);
    CHECK(rig.position() == 0);
    CHECK(rig.selected() == "4:1");
    rig.turn(1, 1000);
    CHECK(rig.slotInView(slot).number == 4);
    rig.undo();
    CHECK(rig.slotInView(slot).number == 5);
    rig.undo();
    CHECK(rig.order() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("the wheel scrolls without editing when the pointer or selection leaves a single pattern")
{
    WheelRig rig;
    const OrderSlot slot{3, 0};
    rig.tap(slot);
    rig.pointer = rig.middleOf(slot);
    rig.turn(-0.5f);
    CHECK(rig.slotInView(slot).number == 3);
    rig.turn(-0.5f);
    REQUIRE(rig.slotInView(slot).number == 4);
    rig.undo();
    const auto before = rig.order();

    SUBCASE("another pattern") { rig.pointer = rig.middleOf(OrderSlot{2, 0}); }
    SUBCASE("an empty selected slot")
    {
        rig.tap(OrderSlot{3, 1});
        rig.pointer = rig.onPatterns;
    }
    SUBCASE("a whole column") { rig.tap(3); }
    SUBCASE("a box that includes the selected pattern")
    {
        rig.mouse.held = Mods{Mods::leftButtonModifier | Mods::shiftModifier};
        rig.drag(OrderSlot{2, 1}, slot);
        REQUIRE(test::find(rig.area, "Delete").getButtonText() == "DELETE BOX");
    }
    const auto selected = rig.selected();
    rig.turn(1);
    REQUIRE(rig.position() > 0);
    const int scrolled = rig.position();
    rig.pointer = rig.middleOf(slot);
    rig.turn(1);
    CHECK(rig.position() > scrolled);
    CHECK(rig.order() == before);
    CHECK(rig.selected() == selected);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("leaving the selected pattern between notches keeps the rest of the turn scrolling")
{
    WheelRig rig;
    const OrderSlot slot{3, 0};
    rig.tap(slot);
    rig.pointer = rig.middleOf(slot);
    rig.turn(-1);
    REQUIRE(rig.slotInView(slot).number == 4);
    auto& columns = *rig.strip.getComponentAt(rig.pointer);
    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto point = columns.getLocalPoint(&rig.strip, rig.onPatterns);
    const juce::MouseEvent away{source, point, {}, 0, 0, 0, 0, 0, &columns, &columns,
                                juce::Time{rig.clock}, point, juce::Time{rig.clock}, 0, false};
    SUBCASE("leave the grid") { columns.mouseExit(away); }
    SUBCASE("move to another row") { columns.mouseMove(away); }
    rig.turn(1);
    CHECK(rig.slotInView(slot).number == 4);
    CHECK(rig.position() > 0);
    rig.undo();
    CHECK(rig.slotInView(slot).number == 3);
}
