#include "../Messages.h"
#include "SongRig.h"

#include "core/edit/SongCommands.h"

#include <numeric>

using namespace iconsequence;
using test::numbered;
using test::SongRig;

namespace {
bool holdsNothing(const Pattern& pattern)
{
    return pattern == Pattern{.id = pattern.id};
}

std::vector<int> allNumbers(int count)
{
    std::vector<int> numbers(static_cast<size_t>(count));
    std::iota(numbers.begin(), numbers.end(), 0);
    return numbers;
}

const std::vector<juce::String> growingButtons{"New pattern", "Clone pattern", "Repeat pattern"};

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
    {"Higher pattern number", 98, "98 05", "99 05", "99 06"},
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
} // namespace

TEST_CASE("NEW adds an empty pattern after this position and moves to it")
{
    SongRig rig({0, 1, 2});
    rig.tap(1);
    rig.press("New pattern");
    CHECK(rig.order() == "00 01 03 02");
    CHECK(rig.shown() == 2);
    CHECK(holdsNothing(rig.app.workspace.shownPattern()));
}

TEST_CASE("CLONE adds a copy with a number of its own")
{
    SongRig rig({0, 1});
    rig.press("Clone pattern");
    CHECK(rig.order() == "00 02 01");
    CHECK(rig.shown() == 1);
    const auto& song = rig.app.editor.song();
    CHECK(song.findPattern(numbered(2))->slots == song.findPattern(numbered(0))->slots);
}

TEST_CASE("REPEAT plays the same pattern once more")
{
    SongRig rig({0, 1});
    rig.tap(1);
    rig.press("Repeat pattern");
    rig.press("Repeat pattern");
    CHECK(rig.order() == "00 01 01 01");
    CHECK(rig.shown() == 3);
    CHECK(rig.app.editor.song().patterns.size() == 2);
}

TEST_CASE("DELETE shows the next position, or the one before at the end of the song")
{
    SongRig rig({0, 1, 2});
    rig.tap(1);
    rig.press("Delete");
    CHECK(rig.order() == "00 02");
    CHECK(rig.shown() == 1);
    rig.press("Delete");
    CHECK(rig.order() == "00");
    CHECK(rig.shown() == 0);
    CHECK_FALSE(holdsNothing(*rig.app.editor.song().findPattern(numbered(1))));
}

TEST_CASE("DELETE is greyed out for the only position")
{
    SongRig rig;
    CHECK(rig.isGreyedOut("Delete"));
    CHECK(rig.tooltip("Delete").contains("needs at least one"));
    rig.press("Repeat pattern");
    CHECK_FALSE(rig.isGreyedOut("Delete"));
}

TEST_CASE("the arrows change the pattern number at this position")
{
    SongRig rig({0, 5});
    rig.tap(1);
    rig.press("Lower pattern number");
    CHECK(rig.order() == "00 04");
    CHECK(holdsNothing(rig.app.workspace.shownPattern()));
    rig.press("Higher pattern number");
    CHECK(rig.order() == "00 05");
    CHECK_FALSE(holdsNothing(rig.app.workspace.shownPattern()));
    CHECK(rig.shown() == 1);
}

TEST_CASE("the arrows stop at 00 and at 99, and say what they will show")
{
    SongRig rig({0, 98});
    CHECK(rig.isGreyedOut("Lower pattern number"));
    CHECK(rig.tooltip("Lower pattern number").contains("Pattern numbers go from 00 to 99."));
    rig.tap(1);
    auto& higher = test::find(rig.area, "Higher pattern number");
    CHECK(higher.getButtonText() == "99");
    rig.press("Higher pattern number");
    CHECK(rig.order() == "00 99");
    CHECK_FALSE(higher.isEnabled());
    CHECK(higher.getButtonText().isEmpty());
}

TEST_CASE("holding an arrow down is one step to undo")
{
    SongRig rig;
    rig.holdDown("Higher pattern number");
    for (int repeats = 0; repeats < 4; ++repeats)
        test::find(rig.area, "Higher pattern number").onClick();
    rig.letGo("Higher pattern number");
    CHECK(rig.order() == "05");
    rig.undo();
    CHECK(rig.order() == "00");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a held arrow stops when playback shows another position")
{
    for (const auto& [title, change] : {std::pair{"Higher pattern number", 1}, std::pair{"Lower pattern number", -1}}) {
        CAPTURE(title);
        SongRig rig({5, 5});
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
        test::find(rig.area, title).onClick(); // Still held, but another position is shown now.
        CHECK(rig.order() == first + " 05");

        rig.letGo(title);
        rig.press(title); // A new press changes the position that is shown now.
        CHECK(rig.order() == first + " " + first);
        rig.undo();
        CHECK(rig.order() == first + " 05");
        rig.undo();
        CHECK(rig.order() == "05 05");
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("an arrow that is held changes no other position after it was switched off at 00 or 99")
{
    for (const auto& test : arrowEnds) {
        CAPTURE(std::string{test.title});
        SongRig rig({test.start, 5});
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
        {"Higher pattern number", {98}, "98", "99"},
    };
    for (const auto& test : cases) {
        for (const auto press : {pressReturn, pressWithScreenReader}) {
            CAPTURE(std::string{test.title});
            SongRig rig(test.song);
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

TEST_CASE("Return on an arrow at 00 or 99 changes the next position once playback has moved on")
{
    for (const auto& test : arrowEnds) {
        for (const auto press : {pressReturn, pressWithScreenReader}) {
            CAPTURE(std::string{test.title});
            SongRig rig({test.start, 5});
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
    pressReturn(rig, "Higher pattern number");
    pressReturn(rig, "Higher pattern number");
    CHECK(rig.order() == "07");
    rig.undo();
    CHECK(rig.order() == "06");
}

TEST_CASE("Return on an arrow that the mouse holds is a step of its own to undo")
{
    SongRig rig({5});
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
    rig.press("Higher pattern number");
    rig.press("Higher pattern number");
    CHECK(rig.order() == "02");
    rig.undo();
    CHECK(rig.order() == "01");
}

TEST_CASE("arranging the song while a slider is held is a step of its own to undo")
{
    SongRig rig({0, 1});
    const juce::Component slider;
    rig.app.workspace.setVelocity(Velocity(90), &slider);

    SUBCASE("with a button")
    {
        rig.press("Repeat pattern");
    }
    SUBCASE("with an arrow")
    {
        rig.press("Higher pattern number");
    }
    SUBCASE("by dragging")
    {
        rig.drag(0, 1);
    }

    CHECK(rig.order() != "00 01");
    rig.undo();
    CHECK(rig.order() == "00 01");
    CHECK(rig.app.editor.song().findPattern(numbered(0))->at({0, 0}) ==
          Slot{Note{.pitch = Pitch{36}, .velocity = Velocity(90)}});
}

TEST_CASE("at 500 positions nothing more can be added, and the buttons say why")
{
    SongRig rig(std::vector<int>(mostOrderEntries - 1, 0));
    for (const auto& button : growingButtons)
        CHECK_FALSE(rig.isGreyedOut(button));
    rig.press("Repeat pattern");
    for (const auto& button : growingButtons) {
        CAPTURE(button);
        CHECK(rig.isGreyedOut(button));
        CHECK(rig.tooltip(button).contains("500"));
    }
    CHECK_FALSE(rig.isGreyedOut("Delete"));
}

TEST_CASE("when all 100 numbers are used, only REPEAT can still add a position")
{
    SongRig rig(allNumbers(100));
    CHECK(rig.isGreyedOut("New pattern"));
    CHECK(rig.isGreyedOut("Clone pattern"));
    CHECK(rig.tooltip("New pattern").contains("100 patterns at most"));
    CHECK_FALSE(rig.isGreyedOut("Repeat pattern"));
}

TEST_CASE("GROUP, then the first and the last position, selects what is between")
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
    CHECK(group.getButtonText() == "GROUP 2 to 4");
    CHECK(rig.shown() == 0); // Selecting does not leave the pattern on screen.

    rig.press("Group");
    CHECK_FALSE(group.getToggleState());
    CHECK(group.getButtonText() == "GROUP");
}

TEST_CASE("nothing is selected until both ends of a group are known")
{
    SongRig rig({0, 1, 2, 3});
    rig.press("Group");
    rig.tap(1);
    CHECK(rig.boxInView(1)->face().span == songs::BoxFace::Span::group);
    CHECK(rig.isGreyedOut("Copy group"));
    CHECK(test::find(rig.area, "Delete").getButtonText() == "DELETE");

    rig.press("New pattern"); // Before the chosen position, which moves up one.
    rig.tap(3);
    CHECK(test::find(rig.area, "Group").getButtonText() == "GROUP 3 to 4");
}

TEST_CASE("when the chosen first position is taken out, GROUP asks for it again")
{
    SongRig rig({0, 1, 2, 3});
    rig.press("Group");
    rig.tap(0);
    rig.press("Delete");
    CHECK(test::find(rig.area, "Group").getButtonText().contains("first"));
    rig.tap(0);
    rig.tap(1);
    CHECK(test::find(rig.area, "Group").getButtonText() == "GROUP 1 to 2");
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

TEST_CASE("a group can be pasted as repeats, after this position")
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
    CHECK(remove.getButtonText() == "DELETE GROUP");
    rig.press("Delete");
    CHECK(rig.order() == "00 03 04");
    CHECK(rig.shown() == 2); // Still pattern 04.
    CHECK(remove.getButtonText() == "DELETE");
    CHECK_FALSE(test::find(rig.area, "Group").getToggleState());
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
    SUBCASE("too many positions")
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
        SongRig rig(allNumbers(99));
        rig.selectGroup(0, 1);
        rig.press("Copy group");
        CHECK_FALSE(rig.isGreyedOut("Paste group as repeats"));
        CHECK(rig.isGreyedOut("Paste group as clones"));
    }
}

TEST_CASE("a group follows its positions when the order changes elsewhere")
{
    SongRig rig({0, 1, 2, 3});
    auto& group = test::find(rig.area, "Group");
    rig.selectGroup(1, 2);
    rig.press("New pattern"); // After position 1, so right before the group
    CHECK(group.getButtonText() == "GROUP 3 to 4");
    rig.undo();
    CHECK(group.getButtonText() == "GROUP 2 to 3");
    rig.redo();
    CHECK(group.getButtonText() == "GROUP 3 to 4");
}

TEST_CASE("a group keeps its positions through several drags, and through undoing them")
{
    SongRig rig({0, 1, 2, 3, 4, 5});
    auto& group = test::find(rig.area, "Group");
    rig.selectGroup(2, 3);
    rig.drag(0, 5);
    CHECK(rig.order() == "01 02 03 04 05 00");
    CHECK(group.getButtonText() == "GROUP 2 to 3");
    rig.drag(4, 0);
    CHECK(rig.order() == "05 01 02 03 04 00");
    CHECK(group.getButtonText() == "GROUP 3 to 4");
    rig.undo();
    CHECK(group.getButtonText() == "GROUP 2 to 3");
    rig.undo();
    CHECK(group.getButtonText() == "GROUP 3 to 4");
    rig.redo();
    CHECK(group.getButtonText() == "GROUP 2 to 3");
}

TEST_CASE("a group stays where it was when a REPEAT of the same pattern is undone")
{
    SongRig rig({0, 0, 1, 2});
    auto& group = test::find(rig.area, "Group");
    rig.selectGroup(1, 2);
    rig.press("Repeat pattern");
    REQUIRE(rig.order() == "00 00 00 01 02");
    CHECK(group.getButtonText() == "GROUP 3 to 4");
    rig.undo();
    CHECK(group.getButtonText() == "GROUP 2 to 3");
    rig.redo();
    CHECK(group.getButtonText() == "GROUP 3 to 4");
}

TEST_CASE("a group comes back to its positions through undo, however alike the patterns are")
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
        CHECK(group.getButtonText() == "GROUP 3 to 5");
        rig.redo();
        CHECK(group.getButtonText() == afterEdit);
        ++tried;
    };
    const auto isSelected = [&](int place) { return place >= selected.first && place <= selected.last; };
    for (int place = 0; place < count; ++place) {
        CAPTURE(place);
        for (const auto* button : {"New pattern", "Repeat pattern", "Higher pattern number"}) {
            CAPTURE(button);
            check([&](SongRig& rig) {
                const auto pattern = numbered(alike[static_cast<std::size_t>(place)]);
                rig.app.workspace.showPattern(pattern, place);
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

TEST_CASE("a position dragged past the edge of its group leaves it, and one dragged in from beside it joins")
{
    SongRig rig({0, 1, 2, 3, 4});
    auto& group = test::find(rig.area, "Group");
    rig.selectGroup(1, 3);

    SUBCASE("out to the left")
    {
        rig.drag(1, 0);
        CHECK(rig.order() == "01 00 02 03 04");
        CHECK(group.getButtonText() == "GROUP 3 to 4");
    }
    SUBCASE("in from the left, which gives the same order")
    {
        rig.drag(0, 1);
        CHECK(rig.order() == "01 00 02 03 04");
        CHECK(group.getButtonText() == "GROUP 1 to 4");
    }
    SUBCASE("out to the right")
    {
        rig.drag(3, 4);
        CHECK(rig.order() == "00 01 02 04 03");
        CHECK(group.getButtonText() == "GROUP 2 to 3");
    }
}

TEST_CASE("another song starts without a group, and without what was copied")
{
    SongRig rig({0, 1, 2});
    rig.selectGroup(0, 1);
    rig.press("Copy group");
    rig.press("New pattern");
    rig.open(test::songPlaying({5, 6}));
    CHECK_FALSE(test::find(rig.area, "Group").getToggleState());
    CHECK(rig.isGreyedOut("Paste group as repeats"));
}

TEST_CASE("a pattern that is on screen without being in the song asks for a position first")
{
    SongRig rig({0, 1});
    rig.tap(1);
    rig.press("Delete");
    rig.app.workspace.showPattern(numbered(1), std::nullopt);
    CHECK(rig.shown() == -1);
    for (const auto* button : {"New pattern", "Repeat pattern", "Delete", "Higher pattern number"}) {
        CAPTURE(button);
        CHECK(rig.isGreyedOut(button));
        CHECK(rig.tooltip(button).contains("Tap a position first."));
    }
}

TEST_CASE("every button has a name and a tooltip, and fits a finger")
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
                CHECK(button->getHeight() >= look::size::touchTarget);
                CHECK(parent.getLocalBounds().contains(button->getBounds()));
                ++buttons;
            }
            check(*child);
        }
    };
    check(rig.area);
    CHECK(buttons == 12);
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

TEST_CASE("nothing here changes the song or the screen while a finger holds the grid")
{
    SongRig rig({0, 1, 2});
    rig.app.workspace.setDragging(true);

    SUBCASE("a button")
    {
        rig.press("New pattern");
    }
    SUBCASE("a tap")
    {
        rig.tap(2);
    }
    SUBCASE("a drag")
    {
        rig.drag(0, 2);
    }
    CHECK(rig.order() == "00 01 02");
    CHECK(rig.shown() == 0);

    rig.app.workspace.setDragging(false);
    rig.tap(2);
    CHECK(rig.shown() == 2);
}
