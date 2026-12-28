#include "../DoubleClickTime.h"
#include "../Messages.h"
#include "SongRig.h"
#include "core/edit/TrackLockCommands.h"

using namespace iconsequence;
using test::numbered;
using test::SongRig;

namespace {
bool isBlank(const SongRig& rig, int number)
{
    const auto* pattern = rig.app.editor.song().findPattern(numbered(number));
    REQUIRE(pattern != nullptr);
    return *pattern == Pattern{.id = pattern->id};
}

bool haveSameNotes(const SongRig& rig, int one, int other)
{
    const auto& song = rig.app.editor.song();
    return song.findPattern(numbered(one))->slots == song.findPattern(numbered(other))->slots;
}

// Four in each column.
std::vector<test::ColumnNumbers> allNumbers()
{
    std::vector<test::ColumnNumbers> columns(mostPatterns / rowCount, test::ColumnNumbers(rowCount));
    int next = 0;
    for (auto& column : columns)
        for (int& number : column)
            number = next++;
    return columns;
}

juce::String wordsOnDelete(SongRig& rig)
{
    return test::find(rig.area, "Delete").getButtonText();
}

const std::vector<juce::String> growingButtons{"New", "Clone", "Repeat"};

// The mouse in a window that is on no screen. It is always at the same point, wherever the real mouse is.
class TestPeer final : public juce::ComponentPeer {
public:
    TestPeer(juce::Component& component, int flags, juce::Point<float> pointerToUse)
        : juce::ComponentPeer(component, flags), pointer(pointerToUse)
    {
    }

    juce::Point<float> localToGlobal(juce::Point<float> position) override { return position; }
    juce::Point<float> globalToLocal(juce::Point<float>) override { return pointer; }
    bool contains(juce::Point<int>, bool) const override { return true; }

    void* getNativeHandle() const override { return nullptr; }
    void setVisible(bool) override {}
    void setTitle(const juce::String&) override {}
    void setBounds(const juce::Rectangle<int>& newBounds, bool) override { bounds = newBounds; }
    juce::Rectangle<int> getBounds() const override { return bounds; }
    void setMinimised(bool) override {}
    bool isMinimised() const override { return false; }
    bool isShowing() const override { return true; }
    void setFullScreen(bool) override {}
    bool isFullScreen() const override { return false; }
    void setIcon(const juce::Image&) override {}
    OptionalBorderSize getFrameSizeIfPresent() const override { return {}; }
    juce::BorderSize<int> getFrameSize() const override { return {}; }
    bool setAlwaysOnTop(bool) override { return false; }
    void toFront(bool) override {}
    void toBehind(juce::ComponentPeer*) override {}
    bool isFocused() const override { return false; }
    void grabFocus() override {}
    void repaint(const juce::Rectangle<int>&) override {}
    void performAnyPendingRepaintsNow() override {}
    void setAlpha(float) override {}
    juce::StringArray getAvailableRenderingEngines() override { return {}; }
    void textInputRequired(juce::Point<int>, juce::TextInputTarget&) override {}

private:
    const juce::Point<float> pointer;
    juce::Rectangle<int> bounds;
};

// Puts the songs area in such a window, with the mouse over one button. JUCE takes it for the real one, so a button
// that is held repeats.
class MouseOver final : public juce::Component {
public:
    MouseOver(juce::Component& area, const juce::Component& button)
        : pointer(area.getLocalPoint(&button, button.getLocalBounds().getCentre()).toFloat())
    {
        setSize(area.getWidth(), area.getHeight());
        addAndMakeVisible(area);
        setVisible(true);
        addToDesktop(juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresKeyPresses);
        release();
    }

    void press() { send(juce::ModifierKeys::leftButtonModifier); }
    void release() { send(juce::ModifierKeys::noModifiers); }

private:
    juce::ComponentPeer* createNewPeer(const juce::DesktopWindowOptions& options) override
    {
        return new TestPeer(*this, options.getStyleFlags(), pointer);
    }

    void send(int modifiers)
    {
        getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, pointer,
                                    juce::ModifierKeys(modifiers), juce::MouseInputSource::defaultPressure,
                                    juce::MouseInputSource::defaultOrientation, juce::Time::currentTimeMillis());
    }

    const juce::Point<float> pointer;
};

struct ArrowEnd {
    const char* title;
    int start;
    const char* original;
    const char* afterFirst;
    const char* afterSecond;
};

// The last step of an arrow, which then switches itself off, and a step at the next position.
const ArrowEnd arrowEnds[] = {
    {"Lower pattern number", 1, "01 05", "00 05", "00 04"},
    {"Higher pattern number", 998, "998 05", "999 05", "999 06"},
};

void pressReturn(SongRig& rig, const juce::String& title)
{
    juce::Component& button = test::find(rig.area, title);
    REQUIRE(button.keyPressed(juce::KeyPress{juce::KeyPress::returnKey}));
    test::deliverMessages();
    rig.deliverChanges();
}

void pressWithScreenReader(SongRig& rig, const juce::String& title)
{
    test::find(rig.area, title).triggerClick(); // What JUCE does for one.
    test::deliverMessages();
    rig.deliverChanges();
}

Identity identityAt(const SongRig& rig, int place)
{
    return rig.app.editor.song().order.at(static_cast<std::size_t>(place)).identity;
}

PatternId patternAt(const SongRig& rig, int place)
{
    return rig.app.editor.song().order.at(static_cast<std::size_t>(place)).at(0).value();
}

int placeOf(const SongRig& rig, Identity identity)
{
    const auto& order = rig.app.editor.song().order;
    const auto found = std::ranges::find(order, identity, &Column::identity);
    REQUIRE(found != order.end());
    return static_cast<int>(found - order.begin());
}

void tapColumn(SongRig& rig, Identity identity)
{
    rig.tap(placeOf(rig, identity));
    REQUIRE(rig.app.workspace.shownColumn().identity == identity);
}

void checkShownAndTypedNote(SongRig& rig, Identity expected, PatternId expectedPattern)
{
    CHECK(rig.app.workspace.shownColumn().identity == expected);
    rig.app.workspace.enterNote(Pitch{100});
    rig.deliverChanges();
    const Pattern* pattern = rig.app.editor.song().findPattern(expectedPattern);
    REQUIRE(pattern != nullptr);
    const auto* note = std::get_if<Note>(&pattern->at({0, 0}));
    REQUIRE(note != nullptr);
    CHECK(note->pitch == Pitch{100});
}
} // namespace

TEST_CASE("NEW, CLONE and REPEAT on one pattern go into the slot to the right")
{
    SongRig rig({{0, 1}, {2}});
    rig.tap(OrderSlot{0, 1});

    SUBCASE("NEW")
    {
        rig.press("New");
        CHECK(rig.order() == "00/01 02/03");
        CHECK(isBlank(rig, 3));
    }
    SUBCASE("CLONE")
    {
        rig.press("Clone");
        CHECK(rig.order() == "00/01 02/03");
        CHECK(haveSameNotes(rig, 3, 1));
    }
    SUBCASE("REPEAT")
    {
        rig.press("Repeat");
        CHECK(rig.order() == "00/01 02/01");
    }
    CHECK(rig.selected() == "2:2"); // So that the next press carries on from there.
    CHECK(rig.selectedInView() == "2:2");
}

TEST_CASE("in a new song, NEW puts pattern 01 to the right of 00, and leaves the rows below empty")
{
    SongRig rig;
    REQUIRE(rig.app.workspace.openSong(makeNewSong(), 0).ok());
    rig.deliverChanges();
    CHECK(rig.order() == "00");
    CHECK(rig.selected() == "1:1");
    rig.press("New");
    CHECK(rig.order() == "00 01");
    CHECK(rig.selected() == "2:1");
    rig.undo();
    CHECK(rig.order() == "00");
    CHECK(rig.selected() == "1:1");
}

TEST_CASE("when the slot to the right is taken, NEW, CLONE and REPEAT put a new column in between")
{
    SongRig rig({{0, 1}, {2, 3}});
    rig.tap(OrderSlot{0, 1});

    SUBCASE("NEW")
    {
        rig.press("New");
        CHECK(rig.order() == "00/01 --/04 02/03");
    }
    SUBCASE("CLONE")
    {
        rig.press("Clone");
        CHECK(rig.order() == "00/01 --/04 02/03");
    }
    SUBCASE("REPEAT")
    {
        rig.press("Repeat");
        CHECK(rig.order() == "00/01 --/01 02/03");
    }
    CHECK(rig.selected() == "2:2");
}

TEST_CASE("behind the last column there is always room")
{
    SongRig rig;
    rig.tap(OrderSlot{0, 0});
    rig.press("Repeat");
    rig.press("Repeat");
    CHECK(rig.order() == "00 00 00");
    CHECK(rig.selected() == "3:1");
    CHECK(rig.app.editor.song().patterns.size() == 1);
}

TEST_CASE("in an empty slot only NEW works, and puts a pattern there")
{
    SongRig rig({{0, 1}, {2}});
    rig.tap(OrderSlot{1, 2});
    for (const auto* button : {"Clone", "Repeat", "Delete", "Lower pattern number", "Higher pattern number"}) {
        CAPTURE(button);
        CHECK(rig.isGreyedOut(button));
        CHECK(rig.tooltip(button).contains("no pattern here"));
    }
    rig.press("New");
    CHECK(rig.order() == "00/01 02/--/03");
    CHECK(rig.selected() == "2:3");
    CHECK_FALSE(rig.isGreyedOut("Clone"));
}

TEST_CASE("NEW, CLONE and REPEAT on a whole column make a column right after it")
{
    SongRig rig({{0, -1, 1, 0}, {2}});

    SUBCASE("NEW has an empty pattern in each row")
    {
        rig.press("New");
        CHECK(rig.order() == "00/--/01/00 03/04/05/06 02");
        for (const int number : {3, 4, 5, 6})
            CHECK(isBlank(rig, number));
    }
    SUBCASE("CLONE gives each pattern one new number, and leaves empty slots empty")
    {
        rig.press("Clone");
        CHECK(rig.order() == "00/--/01/00 03/--/04/03 02");
        CHECK(haveSameNotes(rig, 3, 0));
        CHECK(haveSameNotes(rig, 4, 1));
    }
    SUBCASE("REPEAT keeps the numbers")
    {
        rig.press("Repeat");
        CHECK(rig.order() == "00/--/01/00 00/--/01/00 02");
    }
    CHECK(rig.selected() == "2");
}

TEST_CASE("DELETE empties the slot, and a column with nothing left goes away")
{
    SongRig rig({{0}, {1, 2}, {3}});
    rig.tap(OrderSlot{1, 0});
    rig.press("Delete");
    CHECK(rig.order() == "00 --/02 03");
    CHECK(rig.selected() == "2:1");
    CHECK(rig.isGreyedOut("Delete")); // This slot is empty now.
    rig.tap(OrderSlot{1, 1});
    rig.press("Delete");
    CHECK(rig.order() == "00 03");
    CHECK(rig.selected() == "2:2");
    CHECK_FALSE(isBlank(rig, 1)); // A pattern that no longer plays keeps its notes.
}

TEST_CASE("DELETE on a whole column shows the next one, or the one before at the end of the song")
{
    SongRig rig({{0}, {1, 4}, {2}});
    rig.tap(1);
    rig.press("Delete");
    CHECK(rig.order() == "00 02");
    CHECK(rig.selected() == "2");
    rig.press("Delete");
    CHECK(rig.order() == "00");
    CHECK(rig.selected() == "1");
}

TEST_CASE("Undo shows the last column again after DELETE took it out")
{
    SongRig rig({0, 1, 2});
    SUBCASE("as a whole")
    {
        rig.tap(2);
        rig.press("Delete");
        REQUIRE(rig.selected() == "2");
        rig.undo();
        CHECK(rig.selected() == "3");
        CHECK(rig.selectedInView() == "3");
    }
    SUBCASE("with its only pattern")
    {
        rig.tap(OrderSlot{2, 0});
        rig.press("Delete");
        REQUIRE(rig.selected() == "2:1");
        rig.undo();
        CHECK(rig.selected() == "3:1");
        CHECK(rig.selectedInView() == "3:1");
    }
    CHECK(rig.order() == "00 01 02");
}

TEST_CASE("Undo and Redo show what comes back into the song, also when somebody looked elsewhere meanwhile")
{
    SongRig rig(std::vector<test::ColumnNumbers>{{0}, {1}, {2, 3}, {4}});
    SUBCASE("a column")
    {
        rig.tap(1);
        rig.press("Delete");
        rig.tap(0);
        rig.undo();
        CHECK(rig.selected() == "2");
    }
    SUBCASE("a pattern")
    {
        rig.tap(OrderSlot{2, 1});
        rig.press("Delete");
        rig.tap(0);
        rig.undo();
        CHECK(rig.shown() == 2);
    }
    SUBCASE("a pattern that had another number")
    {
        rig.tap(OrderSlot{2, 1});
        rig.press("Higher pattern number");
        rig.tap(0);
        rig.undo();
        CHECK(rig.shown() == 2);
    }
    SUBCASE("a new column, by Redo")
    {
        rig.tap(3);
        rig.press("New");
        rig.undo();
        REQUIRE(rig.selected() == "4");
        rig.redo();
        CHECK(rig.selected() == "5");
    }
    SUBCASE("a group")
    {
        rig.selectGroup(1, 2);
        rig.tap(2);
        rig.press("Delete");
        rig.tap(0);
        rig.undo();
        CHECK(rig.selected() == "2");
    }
}

TEST_CASE("Undo leaves the screen where it is when it brings nothing back there or elsewhere")
{
    SongRig rig(std::vector<test::ColumnNumbers>{{0}, {1, 2}, {3}, {4}});
    SUBCASE("a new column goes again")
    {
        rig.tap(3);
        rig.press("New");
        rig.tap(1);
    }
    SUBCASE("a column is moved back")
    {
        rig.tap(1);
        rig.drag(2, 3);
    }
    SUBCASE("the pattern on screen is moved back to another column")
    {
        rig.drag(OrderSlot{2, 0}, OrderSlot{1, 0});
        REQUIRE(rig.order() == "00 03/02 01 04");
    }
    SUBCASE("the pattern on screen is moved back to a column that comes back with it")
    {
        rig.drag(OrderSlot{2, 0}, OrderSlot{1, 2});
        REQUIRE(rig.order() == "00 01/02/03 04");
    }
    REQUIRE(rig.shown() == 1);
    rig.undo();
    CHECK(rig.order() == "00 01/02 03 04");
    CHECK(rig.shown() == 1);
}

TEST_CASE("Undo and Redo keep the same column on screen while the song is stopped")
{
    const auto checkHistory = [](SongRig& rig, Identity expected, PatternId expectedPattern, bool isRedo) {
        rig.undo();
        if (isRedo)
            rig.redo();
        checkShownAndTypedNote(rig, expected, expectedPattern);
    };

    for (const auto* button : {"New", "Clone", "Repeat"}) {
        CAPTURE(button);
        for (const bool isRedo : {false, true}) {
            CAPTURE(isRedo);
            {
                INFO("the new column is before the one on screen");
                SongRig rig({0, 1, 2, 3});
                const Identity target = identityAt(rig, 2);
                const PatternId targetPattern = patternAt(rig, 2);
                rig.tap(0);
                rig.press(button);
                const Identity added = identityAt(rig, 1);
                const PatternId addedPattern = patternAt(rig, 1);
                tapColumn(rig, target);
                checkHistory(rig, isRedo ? added : target, isRedo ? addedPattern : targetPattern, isRedo);
            }
            {
                INFO("the new column is after the one on screen");
                SongRig rig({0, 1, 2, 3});
                const Identity target = identityAt(rig, 2);
                const PatternId targetPattern = patternAt(rig, 2);
                rig.tap(3);
                rig.press(button);
                const Identity added = identityAt(rig, 4);
                const PatternId addedPattern = patternAt(rig, 4);
                tapColumn(rig, target);
                checkHistory(rig, isRedo ? added : target, isRedo ? addedPattern : targetPattern, isRedo);
            }
        }
    }

    for (const bool before : {true, false}) {
        CAPTURE(before);
        for (const bool isRedo : {false, true}) {
            CAPTURE(isRedo);
            SongRig rig({0, 1, 2, 3});
            const Identity target = identityAt(rig, 2);
            const PatternId targetPattern = patternAt(rig, 2);
            const int removedPlace = before ? 0 : 3;
            const Identity removed = identityAt(rig, removedPlace);
            const PatternId removedPattern = patternAt(rig, removedPlace);
            rig.tap(removedPlace);
            rig.press("Delete");
            tapColumn(rig, target);
            if (isRedo) {
                rig.undo();
                tapColumn(rig, target);
                rig.redo();
                checkShownAndTypedNote(rig, target, targetPattern);
            } else {
                rig.undo();
                checkShownAndTypedNote(rig, removed, removedPattern);
            }
        }
    }

    for (const int to : {3, 0}) {
        CAPTURE(to);
        for (const bool isRedo : {false, true}) {
            CAPTURE(isRedo);
            SongRig rig({0, 1, 2, 3});
            const Identity target = identityAt(rig, 2);
            const PatternId targetPattern = patternAt(rig, 2);
            tapColumn(rig, target);
            rig.drag(to == 3 ? 0 : 3, to);
            REQUIRE(rig.app.workspace.shownColumn().identity == target);
            checkHistory(rig, target, targetPattern, isRedo);
        }
    }
}

TEST_CASE("DELETE is greyed out for the only column and for the only pattern")
{
    SongRig rig;
    CHECK(rig.isGreyedOut("Delete"));
    CHECK(rig.tooltip("Delete").contains("needs at least one"));
    rig.tap(OrderSlot{0, 0});
    CHECK(rig.isGreyedOut("Delete"));
    CHECK(rig.tooltip("Delete").contains("needs at least one"));
    rig.press("Repeat");
    CHECK_FALSE(rig.isGreyedOut("Delete"));
}

TEST_CASE("the tooltips say whether a button means one pattern or the whole column")
{
    SongRig rig({{0, 1}, {2}});
    for (const auto& button : growingButtons)
        CHECK(rig.tooltip(button).contains("column"));
    CHECK(rig.tooltip("Delete").contains("column"));
    rig.tap(OrderSlot{0, 1});
    for (const auto& button : growingButtons)
        CHECK(rig.tooltip(button).contains("pattern"));
    CHECK(rig.tooltip("Delete").contains("this pattern"));
}

TEST_CASE("the arrows change the pattern number in the selected slot")
{
    SongRig rig({{0}, {1, 5}});
    rig.tap(OrderSlot{1, 1});
    rig.press("Lower pattern number");
    CHECK(rig.order() == "00 01/04");
    CHECK(isBlank(rig, 4));
    rig.press("Higher pattern number");
    CHECK(rig.order() == "00 01/05");
    CHECK_FALSE(isBlank(rig, 5));
    CHECK(rig.selected() == "2:2");
}

TEST_CASE("the arrows for the number need one selected pattern")
{
    SongRig rig({{0, 1}});
    for (const auto* arrow : {"Lower pattern number", "Higher pattern number"}) {
        CHECK(rig.isGreyedOut(arrow));
        CHECK(rig.tooltip(arrow).contains("Tap one pattern"));
    }
}

TEST_CASE("the arrows stop at the first and the last number, and say what they will play")
{
    SongRig rig({0, 998});
    rig.tap(OrderSlot{0, 0});
    CHECK(rig.isGreyedOut("Lower pattern number"));
    CHECK(rig.tooltip("Lower pattern number").contains("Pattern numbers go from 0 to 999."));
    rig.tap(OrderSlot{1, 0});
    CHECK(rig.tooltip("Higher pattern number").contains("Plays pattern 999 here instead."));
    rig.press("Higher pattern number");
    CHECK(rig.order() == "00 999");
    CHECK(rig.isGreyedOut("Higher pattern number"));
}

TEST_CASE("holding an arrow down is one step to undo")
{
    SongRig rig;
    rig.tap(OrderSlot{0, 0});
    rig.holdDown("Higher pattern number");
    for (int repeats = 0; repeats < 4; ++repeats)
        test::find(rig.area, "Higher pattern number").onClick();
    rig.letGo("Higher pattern number");
    CHECK(rig.order() == "05");
    rig.undo();
    CHECK(rig.order() == "00");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a held arrow stops when playback shows another column")
{
    for (const auto& [title, change] : {std::pair{"Higher pattern number", 1}, std::pair{"Lower pattern number", -1}}) {
        CAPTURE(title);
        SongRig rig({5, 5});
        rig.tap(OrderSlot{0, 0});
        rig.app.workspace.togglePlay();
        rig.run(SongRig::framesPerStep / 2);
        rig.runSteps(stepCount - 1);
        REQUIRE(rig.shown() == 0);
        const std::string first = songs::patternName(5 + change).toStdString();

        rig.holdDown(title);
        CHECK(rig.order() == first + " 05");

        for (int step = 0; step < stepCount && rig.shown() != 1; ++step)
            rig.runSteps(1);
        REQUIRE(rig.shown() == 1);
        test::find(rig.area, title).onClick(); // Still held, but another column is shown now.
        CHECK(rig.order() == first + " 05");

        rig.letGo(title);
        rig.press(title); // A new press changes the column that is shown now.
        CHECK(rig.order() == first + " " + first);
        rig.undo();
        CHECK(rig.order() == first + " 05");
        rig.undo();
        CHECK(rig.order() == "05 05");
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("an arrow that is held changes no other column after it was switched off at the last number")
{
    for (const auto& test : arrowEnds) {
        CAPTURE(std::string{test.title});
        SongRig rig({test.start, 5});
        rig.tap(OrderSlot{0, 0});
        auto& arrow = test::find(rig.area, test.title);
        int clicks = 0;
        arrow.onClick = [&clicks, click = arrow.onClick] {
            ++clicks;
            click();
        };
        MouseOver mouse(rig.area, arrow);

        rig.app.workspace.togglePlay();
        rig.run(SongRig::framesPerStep / 2);
        rig.runSteps(stepCount - 1);
        REQUIRE(rig.shown() == 0);
        mouse.press();
        CHECK(rig.order() == std::string{test.afterFirst});
        CHECK_FALSE(arrow.isEnabled());

        rig.runSteps(1);
        REQUIRE(rig.shown() == 1);
        CHECK(arrow.isEnabled());
        const int clicksBefore = clicks;
        for (int wait = 0; wait < 500 && clicks == clicksBefore; ++wait)
            SongRig::waitForTimers(10);
        REQUIRE(clicks > clicksBefore); // The arrow repeats again, now that it is back.
        CHECK(rig.order() == std::string{test.afterFirst});

        mouse.release();
        mouse.press();
        CHECK(rig.order() == std::string{test.afterSecond});
        mouse.release();
        rig.undo();
        CHECK(rig.order() == std::string{test.afterFirst});
        rig.undo();
        CHECK(rig.order() == std::string{test.original});
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("Return works again on a button that switched itself off and came back by Undo")
{
    struct Case {
        const char* title;
        std::vector<int> song;
        const char* before;
        const char* after;
    };
    const Case cases[] = {
        {"Delete", {0, 1}, "00 01", "01"},
        {"Lower pattern number", {1}, "01", "00"},
        {"Higher pattern number", {998}, "998", "999"},
    };
    for (const auto& test : cases) {
        for (const auto press : {pressReturn, pressWithScreenReader}) {
            CAPTURE(std::string{test.title});
            SongRig rig(test.song);
            rig.tap(OrderSlot{0, 0});
            for (int round = 0; round < 3; ++round) {
                CAPTURE(round);
                press(rig, test.title);
                CHECK(rig.order() == std::string{test.after});
                CHECK(rig.isGreyedOut(test.title));
                rig.undo();
                CHECK(rig.order() == std::string{test.before});
            }
        }
    }
}

TEST_CASE("Return on an arrow at the last number changes the next column once playback has moved on")
{
    for (const auto& test : arrowEnds) {
        for (const auto press : {pressReturn, pressWithScreenReader}) {
            CAPTURE(std::string{test.title});
            SongRig rig({test.start, 5});
            rig.tap(OrderSlot{0, 0});
            rig.app.workspace.togglePlay();
            rig.run(SongRig::framesPerStep / 2);
            rig.runSteps(stepCount - 1);
            press(rig, test.title);
            CHECK(rig.order() == std::string{test.afterFirst});
            CHECK(rig.isGreyedOut(test.title));

            rig.runSteps(1);
            REQUIRE(rig.shown() == 1);
            press(rig, test.title);
            CHECK(rig.order() == std::string{test.afterSecond});
            rig.undo();
            CHECK(rig.order() == std::string{test.afterFirst});
            rig.undo();
            CHECK(rig.order() == std::string{test.original});
        }
    }
}

TEST_CASE("pressing Return twice on an arrow is two steps to undo")
{
    SongRig rig({5});
    rig.tap(OrderSlot{0, 0});
    pressReturn(rig, "Higher pattern number");
    pressReturn(rig, "Higher pattern number");
    CHECK(rig.order() == "07");
    rig.undo();
    CHECK(rig.order() == "06");
}

TEST_CASE("DELETE takes a double click for one click when the first one has taken out a copy by right click")
{
    const test::DoubleClickTime time{10000}; // However slow the computer is
    SongRig rig({{0, 1}, {4, 5}, {8, 9}});
    rig.tap(OrderSlot{1, 1});
    rig.mouse.held = juce::ModifierKeys::rightButtonModifier;
    rig.tap(OrderSlot{2, 2});
    REQUIRE(rig.order() == "00/01 04/05 08/09/02");

    MouseOver mouse(rig.area, test::find(rig.area, "Delete"));
    for (int click = 0; click < 2; ++click) {
        mouse.press();
        mouse.release();
        rig.deliverChanges();
        CHECK(rig.order() == "00/01 04/05 08/09");
        CHECK(rig.selected() == "2:2");
    }
}

TEST_CASE("Return on an arrow that the mouse holds is a step of its own to undo")
{
    SongRig rig({5});
    rig.tap(OrderSlot{0, 0});
    rig.holdDown("Higher pattern number");
    pressReturn(rig, "Higher pattern number");
    CHECK(rig.order() == "07");
    rig.undo();
    CHECK(rig.order() == "06");
    rig.letGo("Higher pattern number");
}

TEST_CASE("pressing an arrow twice is two steps to undo")
{
    SongRig rig;
    rig.tap(OrderSlot{0, 0});
    rig.press("Higher pattern number");
    rig.press("Higher pattern number");
    CHECK(rig.order() == "02");
    rig.undo();
    CHECK(rig.order() == "01");
}

TEST_CASE("arranging the song while a slider is held is a step of its own to undo")
{
    SongRig rig({0, 1});
    rig.tap(OrderSlot{0, 0});
    const juce::Component slider;
    rig.app.workspace.setVelocity(Velocity(90), &slider);

    SUBCASE("with a button")
    {
        rig.press("Repeat");
    }
    SUBCASE("with an arrow")
    {
        rig.press("Higher pattern number");
    }
    SUBCASE("by dragging a column")
    {
        rig.drag(0, 1);
    }
    SUBCASE("by dragging a pattern")
    {
        rig.drag(OrderSlot{0, 0}, OrderSlot{1, 2});
    }

    CHECK(rig.order() != "00 01");
    rig.undo();
    CHECK(rig.order() == "00 01");
    CHECK(rig.app.editor.song().findPattern(numbered(0))->at({0, 0}) ==
          Slot{Note{.pitch = Pitch{36}, .velocity = Velocity(90)}});
}

TEST_CASE("at 500 columns no other one can be added, and the buttons say why")
{
    SongRig rig(std::vector<int>(mostOrderEntries - 1, 0));
    for (const auto& button : growingButtons)
        CHECK_FALSE(rig.isGreyedOut(button));
    rig.press("Repeat");
    const auto checkAllRefuse = [&] {
        for (const auto& button : growingButtons) {
            CAPTURE(button);
            CHECK(rig.isGreyedOut(button));
            CHECK(rig.tooltip(button).contains("500"));
        }
        CHECK_FALSE(rig.isGreyedOut("Delete"));
    };
    checkAllRefuse();
    rig.tap(OrderSlot{0, 0}); // The slot to the right is taken.
    checkAllRefuse();

    rig.tap(OrderSlot{0, 1});
    rig.press("New"); // An empty slot takes a pattern all the same.
    CHECK_FALSE(rig.isGreyedOut("Repeat"));
}

TEST_CASE("when all 1,000 numbers are used, only REPEAT can still add something")
{
    SongRig rig(allNumbers());
    for (const bool isWholeColumn : {true, false}) {
        CAPTURE(isWholeColumn);
        if (!isWholeColumn)
            rig.tap(OrderSlot{0, 0});
        CHECK(rig.isGreyedOut("New"));
        CHECK(rig.isGreyedOut("Clone"));
        CHECK(rig.tooltip("New").contains("patterns at most"));
        CHECK_FALSE(rig.isGreyedOut("Repeat"));
    }
}

TEST_CASE("GROUP, then the first and the last column, selects what is between")
{
    SongRig rig({0, 1, 2, 3, 4});
    auto& group = test::find(rig.area, "Group");
    CHECK_FALSE(group.getToggleState());
    rig.press("Group");
    CHECK(group.getToggleState());
    CHECK(group.getButtonText().contains("first"));
    rig.tap(3);
    CHECK(group.getButtonText().contains("last"));
    rig.tap(1);
    CHECK(group.getButtonText() == "GROUP 2-4");
    CHECK(rig.selected() == "1"); // Choosing a group does not leave the column on screen.

    rig.press("Group");
    CHECK_FALSE(group.getToggleState());
    CHECK(group.getButtonText() == "GROUP");
}

TEST_CASE("nothing is selected until both ends of a group are known")
{
    SongRig rig({0, 1, 2, 3});
    rig.press("Group");
    rig.tap(1);
    CHECK(rig.numberInView(1).span == songs::NumberFace::Span::group);
    CHECK(rig.isGreyedOut("Copy group"));
    CHECK(test::find(rig.area, "Delete").getButtonText() == "DELETE");

    rig.press("New"); // Before the chosen column, which moves up one.
    rig.tap(3);
    CHECK(test::find(rig.area, "Group").getButtonText() == "GROUP 3-4");
}

TEST_CASE("when the chosen first column is taken out, GROUP asks for it again")
{
    SongRig rig({0, 1, 2, 3});
    rig.press("Group");
    rig.tap(0);
    rig.press("Delete");
    CHECK(test::find(rig.area, "Group").getButtonText().contains("first"));
    rig.tap(0);
    rig.tap(1);
    CHECK(test::find(rig.area, "Group").getButtonText() == "GROUP 1-2");
}

TEST_CASE("GROUP can be cancelled halfway")
{
    SongRig rig({0, 1, 2});
    rig.press("Group");
    rig.tap(1);
    rig.press("Group");
    rig.tap(2);
    CHECK(rig.shown() == 2);
    CHECK_FALSE(test::find(rig.area, "Group").getToggleState());
}

TEST_CASE("tapping inside a group keeps it, and tapping outside ends it")
{
    SongRig rig({0, 1, 2, 3, 4});
    rig.selectGroup(1, 3);
    rig.tap(2);
    CHECK(rig.shown() == 2);
    CHECK(test::find(rig.area, "Group").getToggleState());
    rig.tap(4);
    CHECK(rig.shown() == 4);
    CHECK_FALSE(test::find(rig.area, "Group").getToggleState());
}

TEST_CASE("a group can be pasted as repeats, after this column")
{
    SongRig rig({0, 1, 1, 2, 3});
    rig.selectGroup(1, 3);
    rig.press("Copy group");
    rig.tap(4);
    rig.press("Paste group as repeats");
    CHECK(rig.order() == "00 01 01 02 03 01 01 02");
    CHECK(rig.shown() == 7);
    rig.undo();
    CHECK(rig.order() == "00 01 01 02 03");
}

TEST_CASE("a group can be pasted as clones, and a pattern that plays twice is copied once")
{
    SongRig rig({0, 1, 1, 2});
    rig.selectGroup(1, 3);
    rig.press("Copy group");
    rig.tap(3);
    rig.press("Paste group as clones");
    CHECK(rig.order() == "00 01 01 02 03 03 04");
    rig.press("Paste group as clones");
    CHECK(rig.order() == "00 01 01 02 03 03 04 05 05 06");
}

TEST_CASE("a pasted clone holds the notes from when Copy was pressed, and a repeat holds those of now")
{
    SongRig rig({0});
    const Slot before = rig.at(0, 0);
    rig.selectGroup(0, 0);
    rig.press("Copy group");
    rig.put(0, 0, Stop{});

    rig.press("Paste group as clones");
    CHECK(rig.order() == "00 01");
    CHECK(rig.at(0, 0) == before);
    rig.press("Paste group as repeats");
    CHECK(rig.order() == "00 01 00");
    CHECK(rig.at(0, 0) == Slot{Stop{}});
}

TEST_CASE("with a group selected, DELETE takes out the group")
{
    SongRig rig({0, 1, 2, 3, 4});
    rig.tap(4);
    rig.selectGroup(1, 2);
    auto& remove = test::find(rig.area, "Delete");
    CHECK(remove.getButtonText() == "DELETE 2-3");
    rig.press("Delete");
    CHECK(rig.order() == "00 03 04");
    CHECK(rig.shown() == 2); // Still pattern 04.
    CHECK(remove.getButtonText() == "DELETE");
    CHECK_FALSE(test::find(rig.area, "Group").getToggleState());
}

TEST_CASE("DELETE takes out a new pattern beside a group, not the group")
{
    SongRig rig(std::vector<test::ColumnNumbers>{{0}, {1}, {2}, {3}, {4}});
    rig.selectGroup(1, 2);
    rig.tap(OrderSlot{4, 1});
    rig.press("New");
    REQUIRE(rig.order() == "00 01 02 03 04/05");
    CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
    rig.press("Delete");
    CHECK(rig.order() == "00 01 02 03 04");
    CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
    CHECK(rig.selected() == "5:2");
}

TEST_CASE("DELETE says and takes out the group again after a tap inside it")
{
    SongRig rig(std::vector<test::ColumnNumbers>{{0}, {1}, {2}, {3}, {4}});
    rig.selectGroup(1, 2);
    rig.tap(OrderSlot{4, 1});
    rig.press("New");
    auto& remove = test::find(rig.area, "Delete");
    CHECK(remove.getButtonText() == "DELETE");
    CHECK(rig.tooltip("Delete").contains("this pattern"));
    rig.tap(OrderSlot{1, 0});
    CHECK(remove.getButtonText() == "DELETE 2-3");
    CHECK(rig.tooltip("Delete").contains("columns 2 to 3"));
    rig.press("Delete");
    CHECK(rig.order() == "00 03 04/05");
}

TEST_CASE("DELETE after CLONE or REPEAT beside a group takes out what the frame shows")
{
    for (const auto* button : {"Clone", "Repeat"}) {
        CAPTURE(button);
        SongRig rig(std::vector<test::ColumnNumbers>{{0}, {1}, {2}, {3}, {4}});
        rig.selectGroup(1, 2);
        rig.tap(OrderSlot{4, 1});
        rig.press("New");
        rig.press(button);
        REQUIRE(rig.selected() == "6:2");
        CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
        rig.press("Delete");
        CHECK(rig.order() == "00 01 02 03 04/05");
        CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
    }
}

TEST_CASE("undo after DELETE beside a group brings back exactly what was there")
{
    SongRig rig(std::vector<test::ColumnNumbers>{{0}, {1}, {2}, {3}, {4}});
    rig.selectGroup(1, 2);
    rig.tap(OrderSlot{4, 1});
    rig.press("New");
    const auto before = rig.order();
    const auto pattern = rig.app.editor.song().order.at(4).at(1);
    REQUIRE(before == "00 01 02 03 04/05");
    rig.press("Delete");
    REQUIRE(rig.order() == "00 01 02 03 04");
    rig.undo();
    CHECK(rig.order() == before);
    CHECK(rig.app.editor.song().order.at(4).at(1) == pattern);
    CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
    CHECK(rig.selected() == "5:2");
}

TEST_CASE("a second DELETE after a new column beside the group does not take out the group")
{
    SUBCASE("before the group")
    {
        SongRig rig({0, 1, 2, 3});
        rig.tap(OrderSlot{0, 0});
        rig.selectGroup(1, 2);
        rig.press("Repeat");
        REQUIRE(rig.order() == "00 00 01 02 03");
        rig.press("Delete");
        REQUIRE(rig.order() == "00 01 02 03");
        CHECK(rig.selected() == "2:1"); // Now in the group, but nobody chose it.
        CHECK(wordsOnDelete(rig) == "DELETE");
        rig.press("Delete");
        CHECK(rig.order() == "00 02 03");
    }
    SUBCASE("after the group, at the end of the song")
    {
        SongRig rig({0, 1, 2});
        rig.tap(OrderSlot{2, 0});
        rig.selectGroup(1, 2);
        rig.press("Repeat");
        REQUIRE(rig.order() == "00 01 02 02");
        rig.press("Delete");
        REQUIRE(rig.order() == "00 01 02");
        CHECK(rig.selected() == "3:1");
        CHECK(wordsOnDelete(rig) == "DELETE");
        rig.press("Delete");
        CHECK(rig.order() == "00 01");
    }
}

TEST_CASE("undo and redo leave the words on DELETE as they were")
{
    SongRig rig({0, 1, 2, 3});
    rig.tap(OrderSlot{0, 0});
    rig.selectGroup(1, 2);
    rig.press("Repeat");
    REQUIRE(wordsOnDelete(rig) == "DELETE");
    rig.press("Delete");
    rig.undo();
    REQUIRE(rig.order() == "00 00 01 02 03");
    CHECK(wordsOnDelete(rig) == "DELETE");
    rig.redo();
    CHECK(wordsOnDelete(rig) == "DELETE");
}

TEST_CASE("the arrows and moves outside a group leave DELETE for the group")
{
    SongRig rig(std::vector<test::ColumnNumbers>{{0}, {1}, {2}, {3}, {4, 5}});
    rig.tap(OrderSlot{0, 0});
    rig.selectGroup(1, 2);
    SUBCASE("an arrow")
    {
        rig.press("Higher pattern number");
        CHECK(rig.order() == "01 01 02 03 04/05");
    }
    SUBCASE("a column moved inside the group")
    {
        rig.drag(1, 2);
        CHECK(rig.order() == "00 02 01 03 04/05");
    }
    SUBCASE("a column moved outside the group")
    {
        rig.drag(3, 4);
        CHECK(rig.order() == "00 01 02 04/05 03");
    }
    SUBCASE("a pattern moved outside the group")
    {
        rig.drag(OrderSlot{4, 1}, OrderSlot{3, 1});
        CHECK(rig.order() == "00 01 02 03/05 04");
    }
    CHECK(wordsOnDelete(rig) == "DELETE 2-3");
}

TEST_CASE("what is dragged into or out of a group leaves DELETE for the green frame")
{
    SongRig rig(std::vector<test::ColumnNumbers>{{0}, {1}, {2}, {3}, {4, 5}});
    rig.selectGroup(1, 3);
    rig.tap(OrderSlot{0, 1});
    REQUIRE(wordsOnDelete(rig) == "DELETE");
    SUBCASE("a pattern into the group")
    {
        rig.drag(OrderSlot{4, 1}, OrderSlot{1, 1});
        CHECK(rig.selected() == "2:2");
        CHECK(wordsOnDelete(rig) == "DELETE");
        rig.press("Delete");
        CHECK(rig.order() == "00 01 02 03 04");
    }
    SUBCASE("a column into the group")
    {
        rig.drag(0, 1);
        CHECK(rig.app.workspace.group() == PlaceRange{0, 3});
        CHECK(wordsOnDelete(rig) == "DELETE");
    }
    SUBCASE("a column out to the left")
    {
        rig.drag(1, 0);
        CHECK(rig.app.workspace.group() == PlaceRange{2, 3});
        CHECK(wordsOnDelete(rig) == "DELETE");
    }
    SUBCASE("a column out to the right")
    {
        rig.drag(3, 4);
        CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
        CHECK(wordsOnDelete(rig) == "DELETE");
    }
}

TEST_CASE("something new inside a group does not change what DELETE takes out")
{
    SongRig rig({0, 1, 2, 3});
    rig.selectGroup(1, 2);
    SUBCASE("the group")
    {
        rig.tap(OrderSlot{1, 0});
        rig.press("New"); // Between the two, so the group grows.
        CHECK(wordsOnDelete(rig) == "DELETE 2-4");
    }
    SUBCASE("the green frame")
    {
        rig.tap(OrderSlot{0, 1});
        rig.press("New");
        rig.press("Clone"); // The next slot is empty, and it is in the group.
        REQUIRE(rig.order() == "00/04 01/05 02 03");
        CHECK(wordsOnDelete(rig) == "DELETE");
        rig.press("Delete");
        CHECK(rig.order() == "00/04 01 02 03");
    }
}

TEST_CASE("after a group is pasted outside the selected one, DELETE takes out what the green frame shows")
{
    for (const auto* button : {"Paste group as clones", "Paste group as repeats"}) {
        CAPTURE(button);
        SongRig rig({0, 1, 2, 3});
        rig.selectGroup(1, 2);
        rig.press("Copy group");
        rig.press(button);
        CHECK(rig.selected() == "3");
        CHECK(rig.app.workspace.group() == PlaceRange{3, 4});
        CHECK(wordsOnDelete(rig) == "DELETE");
    }
}

TEST_CASE("a group that is the whole song cannot be deleted")
{
    SongRig rig({0, 1, 2});
    rig.selectGroup(0, 2);
    CHECK(rig.isGreyedOut("Delete"));
    CHECK(rig.tooltip("Delete").contains("needs at least one"));
}

TEST_CASE("the group buttons are greyed out until there is something to work on")
{
    SongRig rig({0, 1, 2});
    CHECK(rig.isGreyedOut("Copy group"));
    CHECK(rig.tooltip("Copy group").contains("Select a group first."));
    CHECK(rig.isGreyedOut("Paste group as clones"));
    CHECK(rig.isGreyedOut("Paste group as repeats"));
    CHECK(rig.tooltip("Paste group as repeats").contains("Nothing is copied yet."));
    rig.selectGroup(0, 1);
    rig.press("Copy group");
    CHECK_FALSE(rig.isGreyedOut("Paste group as clones"));
    CHECK_FALSE(rig.isGreyedOut("Paste group as repeats"));
}

TEST_CASE("a group that does not fit is not pasted at all")
{
    SUBCASE("too many columns")
    {
        SongRig rig(std::vector<int>(mostOrderEntries - 1, 0));
        rig.selectGroup(0, 1);
        rig.press("Copy group");
        CHECK(rig.isGreyedOut("Paste group as repeats"));
        CHECK(rig.isGreyedOut("Paste group as clones"));
        CHECK(rig.tooltip("Paste group as repeats").contains("500"));
    }
    SUBCASE("too few free numbers")
    {
        SongRig rig(allNumbers());
        rig.selectGroup(0, 1);
        rig.press("Copy group");
        CHECK_FALSE(rig.isGreyedOut("Paste group as repeats"));
        CHECK(rig.isGreyedOut("Paste group as clones"));
    }
}

TEST_CASE("a group follows its columns when the order changes elsewhere")
{
    SongRig rig({0, 1, 2, 3});
    auto& group = test::find(rig.area, "Group");
    rig.selectGroup(1, 2);
    rig.press("New"); // After column 1, so right before the group
    CHECK(group.getButtonText() == "GROUP 3-4");
    rig.undo();
    CHECK(group.getButtonText() == "GROUP 2-3");
    rig.redo();
    CHECK(group.getButtonText() == "GROUP 3-4");
}

TEST_CASE("a group keeps its columns through several drags, and through undoing them")
{
    SongRig rig({0, 1, 2, 3, 4, 5});
    auto& group = test::find(rig.area, "Group");
    rig.selectGroup(2, 3);
    rig.drag(0, 5);
    CHECK(rig.order() == "01 02 03 04 05 00");
    CHECK(group.getButtonText() == "GROUP 2-3");
    rig.drag(4, 0);
    CHECK(rig.order() == "05 01 02 03 04 00");
    CHECK(group.getButtonText() == "GROUP 3-4");
    rig.undo();
    CHECK(group.getButtonText() == "GROUP 2-3");
    rig.undo();
    CHECK(group.getButtonText() == "GROUP 3-4");
    rig.redo();
    CHECK(group.getButtonText() == "GROUP 2-3");
}

TEST_CASE("Undo gives a group the columns back that it had")
{
    SongRig rig({0, 1, 2, 3, 4});
    auto& group = test::find(rig.area, "Group");
    rig.tap(OrderSlot{0, 0});
    SUBCASE("its first one, after a second DELETE beside it")
    {
        rig.selectGroup(1, 2);
        rig.press("Repeat");
        rig.press("Delete");
        rig.press("Delete");
        REQUIRE(rig.order() == "00 02 03 04");
        REQUIRE(group.getButtonText() == "GROUP 2-2");
        rig.undo();
        CHECK(rig.order() == "00 01 02 03 04");
        CHECK(group.getButtonText() == "GROUP 2-3");
        CHECK(wordsOnDelete(rig) == "DELETE");
        rig.undo();
        CHECK(group.getButtonText() == "GROUP 3-4");
        rig.redo();
        rig.redo();
        CHECK(group.getButtonText() == "GROUP 2-2");
    }
    SUBCASE("several, one after the other")
    {
        rig.selectGroup(1, 3);
        rig.press("Repeat");
        for (int press = 0; press < 3; ++press)
            rig.press("Delete");
        REQUIRE(rig.order() == "00 03 04");
        REQUIRE(group.getButtonText() == "GROUP 2-2");
        rig.undo();
        CHECK(group.getButtonText() == "GROUP 2-3");
        rig.undo();
        CHECK(group.getButtonText() == "GROUP 2-4");
    }
    SUBCASE("one that was dragged out")
    {
        rig.selectGroup(1, 3);
        rig.drag(3, 4);
        REQUIRE(group.getButtonText() == "GROUP 2-3");
        rig.undo();
        CHECK(group.getButtonText() == "GROUP 2-4");
        rig.redo();
        CHECK(group.getButtonText() == "GROUP 2-3");
    }
}

TEST_CASE("Undo does not bring back a group that nobody has selected any more")
{
    SongRig rig({0, 1, 2, 3, 4});
    auto& group = test::find(rig.area, "Group");
    rig.tap(OrderSlot{0, 0});
    rig.selectGroup(1, 2);
    SUBCASE("because DELETE took all of it out")
    {
        rig.press("Delete");
        rig.undo();
        CHECK(rig.order() == "00 01 02 03 04");
        CHECK(group.getButtonText() == "GROUP");
    }
    SUBCASE("because Undo took all of it out")
    {
        rig.tap(4);
        rig.press("Repeat");
        rig.press("Repeat");
        REQUIRE(rig.order() == "00 01 02 03 04 04 04");
        rig.selectGroup(5, 6);
        REQUIRE(group.getButtonText() == "GROUP 6-7");
        rig.undo();
        rig.undo();
        REQUIRE(group.getButtonText() == "GROUP");
        rig.redo();
        rig.redo();
        CHECK(rig.order() == "00 01 02 03 04 04 04");
        CHECK(group.getButtonText() == "GROUP");
    }
    SUBCASE("because of a tap beside it")
    {
        rig.press("Repeat");
        rig.tap(5);
        rig.undo();
        CHECK(group.getButtonText() == "GROUP");
    }
    SUBCASE("because another one was selected")
    {
        rig.press("Repeat");
        rig.press("Group");
        rig.selectGroup(4, 5);
        rig.undo();
        CHECK(group.getButtonText() == "GROUP 4-5");
    }
}

TEST_CASE("a group stays where it was when a REPEAT of the same pattern is undone")
{
    SongRig rig({0, 0, 1, 2});
    auto& group = test::find(rig.area, "Group");
    rig.selectGroup(1, 2);
    rig.press("Repeat");
    REQUIRE(rig.order() == "00 00 00 01 02");
    CHECK(group.getButtonText() == "GROUP 3-4");
    rig.undo();
    CHECK(group.getButtonText() == "GROUP 2-3");
    rig.redo();
    CHECK(group.getButtonText() == "GROUP 3-4");
}

TEST_CASE("a group comes back to its columns through undo, however alike the patterns are")
{
    const std::vector<int> alike{0, 0, 1, 0, 0, 1, 0};
    const int count = static_cast<int>(alike.size());
    const PlaceRange selected{2, 4};
    int tried = 0;
    const auto check = [&](const auto& edit) {
        SongRig rig(alike);
        const auto before = rig.order();
        auto& group = test::find(rig.area, "Group");
        rig.selectGroup(selected.first, selected.last);
        edit(rig);
        if (rig.order() == before)
            return; // Two equal patterns took turns. Nothing changed for the person.
        const auto afterEdit = group.getButtonText();
        rig.undo();
        REQUIRE(rig.order() == before);
        CHECK(group.getButtonText() == "GROUP 3-5");
        rig.redo();
        CHECK(group.getButtonText() == afterEdit);
        ++tried;
    };
    const auto isSelected = [&](int place) { return place >= selected.first && place <= selected.last; };
    for (int place = 0; place < count; ++place) {
        CAPTURE(place);
        for (const auto* button : {"New", "Repeat", "Higher pattern number"}) {
            CAPTURE(button);
            check([&](SongRig& rig) {
                rig.app.workspace.selectInOrder(place, 0);
                rig.press(button);
            });
        }
        for (int to = 0; to < count; ++to) {
            CAPTURE(to);
            const bool leavesOrJoinsTheGroup = isSelected(place) != isSelected(to);
            const bool couldBeEitherNeighbour = std::abs(place - to) <= 1;
            if (!leavesOrJoinsTheGroup && !couldBeEitherNeighbour)
                check([&](SongRig& rig) { rig.drag(place, to); });
        }
    }
    CHECK(tried > 30);
}

TEST_CASE("a column dragged past the edge of its group leaves it, and one dragged in from beside it joins")
{
    SongRig rig({0, 1, 2, 3, 4});
    auto& group = test::find(rig.area, "Group");
    rig.selectGroup(1, 3);

    SUBCASE("out to the left")
    {
        rig.drag(1, 0);
        CHECK(rig.order() == "01 00 02 03 04");
        CHECK(group.getButtonText() == "GROUP 3-4");
    }
    SUBCASE("in from the left, which gives the same order")
    {
        rig.drag(0, 1);
        CHECK(rig.order() == "01 00 02 03 04");
        CHECK(group.getButtonText() == "GROUP 1-4");
    }
    SUBCASE("out to the right")
    {
        rig.drag(3, 4);
        CHECK(rig.order() == "00 01 02 04 03");
        CHECK(group.getButtonText() == "GROUP 2-3");
    }
}

TEST_CASE("another song starts without a group, and without what was copied")
{
    SongRig rig({0, 1, 2});
    rig.selectGroup(0, 1);
    rig.press("Copy group");
    rig.press("New");
    SUBCASE("without an Undo step") { rig.open(test::songPlaying({5, 6})); }
    SUBCASE("with an Undo step by the time the buttons hear of it")
    {
        REQUIRE(rig.app.workspace.openSong(test::songPlaying({5, 6})).ok());
        REQUIRE(rig.app.workspace.change(setTempo(Tempo{97})));
        rig.deliverChanges();
        REQUIRE(rig.app.editor.canUndo());
    }
    CHECK_FALSE(test::find(rig.area, "Group").getToggleState());
    CHECK(rig.isGreyedOut("Paste group as repeats"));
    CHECK(rig.isGreyedOut("Paste group as clones")); // Clones bring their patterns along.
}

TEST_CASE("a group that was copied in A or B stays there, and the other song says so")
{
    SongRig rig({0, 1, 2});
    auto& desk = rig.model.songDesk();
    const auto show = [&rig, &desk](WhichSong song) {
        desk.show(song);
        rig.deliverChanges();
        desk.changes.dispatchPendingMessages();
        REQUIRE(desk.songInView() == song);
    };
    const auto bothSay = [&rig](const juce::String& words) {
        for (const char* button : {"Paste group as clones", "Paste group as repeats"}) {
            CAPTURE(juce::String{button});
            CHECK(rig.isGreyedOut(button));
            CHECK(rig.tooltip(button).contains(words));
        }
    };
    rig.selectGroup(0, 1);
    rig.press("Copy group");
    show(WhichSong::b);
    bothSay("This group was copied in A. It can only be pasted there.");

    SUBCASE("back in A, it can be pasted")
    {
        show(WhichSong::a);
        rig.tap(2);
        rig.press("Paste group as repeats");
        CHECK(rig.order() == "00 01 02 00 01");
        rig.press("Paste group as clones");
        CHECK(rig.order() == "00 01 02 00 01 03 04");
    }
    SUBCASE("a group from B takes its place")
    {
        rig.press("New");
        rig.selectGroup(0, 1);
        rig.press("Copy group");
        CHECK_FALSE(rig.isGreyedOut("Paste group as repeats"));
        show(WhichSong::a);
        bothSay("This group was copied in B. It can only be pasted there.");
    }
    SUBCASE("a group from B is gone with B, which closes when nobody has changed anything there")
    {
        rig.app.workspace.setGroup(PlaceRange{0, 0});
        rig.press("Copy group");
        show(WhichSong::a);
        REQUIRE_FALSE(desk.isOpen(WhichSong::b));
        bothSay("Nothing is copied yet.");
    }
    SUBCASE("once A has another song, it is gone")
    {
        show(WhichSong::a);
        rig.open(test::songPlaying({5, 6}));
        bothSay("Nothing is copied yet.");
        show(WhichSong::b);
        bothSay("Nothing is copied yet.");
    }
}

TEST_CASE("what was copied stays when Escape takes back the first change to the song")
{
    SongRig rig({0, 1, 2});
    rig.selectGroup(0, 1);
    rig.press("Copy group");
    const juce::Component slider;
    REQUIRE(rig.app.workspace.change(setTempo(Tempo{97}), &slider));
    rig.deliverChanges();
    rig.app.workspace.takeBackSlider(&slider);
    rig.deliverChanges();
    REQUIRE_FALSE(rig.app.editor.canUndo());
    REQUIRE_FALSE(rig.app.editor.canRedo());
    CHECK_FALSE(rig.isGreyedOut("Paste group as repeats"));
}

TEST_CASE("what was copied is gone once Track Lock is switched, because its notes would play other instruments")
{
    SongRig rig({0, 1, 2});
    const auto switchTo = [&rig](const Command& command) {
        REQUIRE(rig.app.workspace.change(command));
        rig.deliverChanges();
    };
    const auto copyGroup = [&rig] {
        rig.press("Copy group");
        REQUIRE_FALSE(rig.isGreyedOut("Paste group as repeats"));
    };
    rig.selectGroup(0, 1); // It stays selected.
    copyGroup();
    switchTo(switchTrackLockOn(makeNewSong().instruments.front()));
    CHECK(rig.isGreyedOut("Paste group as repeats"));
    copyGroup();
    switchTo(setTempo(Tempo{97}));
    CHECK_FALSE(rig.isGreyedOut("Paste group as repeats"));
    switchTo(switchTrackLockOff());
    CHECK(rig.isGreyedOut("Paste group as repeats"));
}

TEST_CASE("every button has a name and a tooltip, and they stand in three rows without touching")
{
    SongRig rig({0, 1, 2});
    int buttons = 0;
    const std::function<void(juce::Component&)> check = [&](juce::Component& parent) {
        for (auto* child : parent.getChildren()) {
            if (auto* button = dynamic_cast<juce::Button*>(child)) {
                CAPTURE(button->getTitle());
                CHECK(button->getTitle().isNotEmpty());
                CHECK(button->getTooltip().length() > button->getTitle().length() + 5);
                CHECK(button->getWidth() >= look::size::touchTarget);
                CHECK(button->getHeight() >= 23);
                CHECK(parent.getLocalBounds().contains(button->getBounds()));
                for (const auto* other : parent.getChildren())
                    if (other != button)
                        CHECK_FALSE(other->getBounds().intersects(button->getBounds()));
                ++buttons;
            }
            check(*child);
        }
    };
    check(rig.area);
    CHECK(buttons == 12);
}

TEST_CASE("the words of every button fit, also the longest ones")
{
    SongRig rig(std::vector<int>(static_cast<std::size_t>(mostOrderEntries), 0));
    std::vector<juce::TextButton*> buttons;
    for (auto* child : rig.area.getChildren())
        if (auto* button = dynamic_cast<juce::TextButton*>(child))
            buttons.push_back(button);
    REQUIRE(buttons.size() == 12);

    look::AppLookAndFeel appLook;
    const auto check = [&] {
        for (auto* button : buttons) {
            const auto words = button->getButtonText();
            CAPTURE(words);
            const auto room = button->getLocalBounds().toFloat().reduced(3.0f, 1.0f);
            juce::GlyphArrangement drawn; // On two lines if they do not fit on one, as the look does it.
            drawn.addFittedText(appLook.getTextButtonFont(*button, button->getHeight()), words, room.getX(),
                                room.getY(), room.getWidth(), room.getHeight(), juce::Justification::centred, 2, 1.0f);
            CHECK(drawn.getNumGlyphs() >= words.removeCharacters(" ").length()); // Nothing is left out.
            CHECK((words.isEmpty() || room.contains(drawn.getBoundingBox(0, -1, true))));
        }
    };
    check();
    rig.press("Group");
    check(); // "Tap the first"
    rig.tap(0);
    check(); // "Tap the last"
    rig.press("Group");
    rig.app.workspace.setGroup(PlaceRange{mostOrderEntries - 2, mostOrderEntries - 1});
    rig.app.workspace.showPlace(mostOrderEntries - 1);
    rig.deliverChanges();
    check(); // "GROUP 499-500", and the same behind DELETE.
}

TEST_CASE("tapping a greyed out button says why, for fingers, which get no tooltip")
{
    SongRig rig;
    auto& button = test::find<songs::SongButton>(rig.area, "Delete");
    struct Messages final : Workspace::Listener {
        void messageToShow(const juce::String& text) override { last = text; }
        juce::String last;
    } said;
    rig.app.workspace.addListener(&said);
    const auto middle = button.getLocalBounds().getCentre().toFloat();
    button.mouseUp({juce::Desktop::getInstance().getMainMouseSource(), middle, juce::ModifierKeys::leftButtonModifier,
                    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &button, &button, juce::Time{}, middle, juce::Time{}, 1, false});
    CHECK(said.last.contains("needs at least one"));
    rig.app.workspace.removeListener(&said);
}

TEST_CASE("another column ends Clone and Select in the grid, and what changes the song waits for them")
{
    const auto clone = &Workspace::pressClone, select = &Workspace::pressSelect;
    for (const auto press : {clone, select}) {
        SongRig rig({0, 1, 2});
        rig.put(0, 0, Note{});
        rig.app.workspace.select(SlotRect::single({0, 0}));
        const auto begin = [&] {
            (rig.app.workspace.*press)();
            REQUIRE(rig.app.workspace.isHalfDone());
        };
        auto& addNew = test::find<songs::SongButton>(rig.area, "New");
        CHECK(addNew.isEnabled());
        begin();
        for (const auto* title : {"New", "Clone", "Repeat", "Delete"}) {
            CAPTURE(title);
            auto& button = test::find<songs::SongButton>(rig.area, title);
            CHECK_FALSE(button.isEnabled());
            CHECK(button.getTooltip().contains("Finish Clone or Select"));
            button.onClick();
        }
        rig.deliverChanges();
        rig.drag(0, 2);
        rig.drag(OrderSlot{0, 0}, OrderSlot{2, 1});
        CHECK(rig.order() == "00 01 02");
        CHECK(rig.app.workspace.isHalfDone());

        rig.tap(0); // The one on screen.
        CHECK(rig.app.workspace.isHalfDone());
        rig.tap(2);
        CHECK_FALSE(rig.app.workspace.isHalfDone());
        CHECK(addNew.isEnabled());
        CHECK_FALSE(addNew.getTooltip().contains("Finish"));
        CHECK(rig.shown() == 2);
        rig.tap(OrderSlot{0, 0});
        CHECK(rig.shown() == 0);
        begin();
        rig.tap(OrderSlot{1, 0});
        CHECK_FALSE(rig.app.workspace.isHalfDone());
        CHECK(rig.selected() == "2:1");
        CHECK(rig.order() == "00 01 02");
    }
}

TEST_CASE("nothing here changes the song or the screen while a finger holds the grid")
{
    SongRig rig({0, 1, 2});
    rig.app.workspace.setDragging(true);

    SUBCASE("a button")
    {
        rig.press("New");
    }
    SUBCASE("a tap on a number")
    {
        rig.tap(2);
    }
    SUBCASE("a tap on a pattern")
    {
        rig.tap(OrderSlot{2, 0});
    }
    SUBCASE("a dragged column")
    {
        rig.drag(0, 2);
    }
    SUBCASE("a dragged pattern")
    {
        rig.drag(OrderSlot{0, 0}, OrderSlot{2, 1});
    }
    CHECK(rig.order() == "00 01 02");
    CHECK(rig.selected() == "1");

    rig.app.workspace.setDragging(false);
    rig.tap(2);
    CHECK(rig.shown() == 2);
}
