// What works on the whole page while Clone or Select waits, and what waits with them.

#include "PageWithButtons.h"
#include "../DoubleClickTime.h"

#include <string>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr SlotPosition start = PageWithButtons::start;

void play(PageWithButtons& rig)
{
    rig.workspace.togglePlay();
    rig.runSteps(1);
}

// What must not change while Clone or Select waits.
struct Waiting {
    explicit Waiting(const PageWithButtons& page)
        : rig(page),
          isCloning(rig.workspace.isCloning()),
          isPlaying(rig.workspace.isPlaying()),
          selection(rig.workspace.selection())
    {
        REQUIRE(rig.workspace.isHalfDone());
    }

    void check() const
    {
        CHECK(rig.workspace.isHalfDone());
        CHECK(rig.workspace.isCloning() == isCloning);
        CHECK(rig.workspace.isPlaying() == isPlaying);
        CHECK(rig.workspace.selection() == selection);
    }

    const PageWithButtons& rig;
    const bool isCloning, isPlaying;
    const SlotRect selection;
};

// JUCE hides this function in its buttons.
std::unique_ptr<juce::AccessibilityHandler> screenReaderViewOf(juce::Component& part)
{
    return part.createAccessibilityHandler();
}

void pressByScreenReader(PageWithButtons& rig, const juce::String& title)
{
    REQUIRE(screenReaderViewOf(find(rig.page, title))->getActions().invoke(juce::AccessibilityActionType::toggle));
    deliverMessages();
}

// Velocity.

struct VelocityPage : PageWithButtons {
    explicit VelocityPage(bool isPlaying = false)
    {
        put(start.track, start.step, noteWith(60, usual));
        workspace.tapSlot(start);
        song = app.editor.song();
        if (isPlaying)
            play(*this);
        clickButton("Velocity");
        checkThatItSays(usual);
    }

    static constexpr int usual = 90;

    juce::Slider& slider() { return find<juce::Slider>(page, "Velocity"); }
    juce::Label& number() { return find<juce::Label>(page, "Velocity number"); }
    juce::Point<float> placeOf(int velocity)
    {
        return {static_cast<float>(slider().getWidth()) / 2, slider().getPositionOfValue(velocity)};
    }

    void openNumberByScreenReader()
    {
        screenReaderViewOf(number())->getActions().invoke(juce::AccessibilityActionType::press);
        deliverMessages();
    }
    void typeDigits(const std::string& digits)
    {
        for (const char digit : digits)
            type(juce::KeyPress{digit, {}, static_cast<juce::juce_wchar>(digit)});
    }

    void checkThatItSays(int velocity)
    {
        deliverChanges();
        CHECK(workspace.velocity() == Velocity(velocity));
        CHECK(juce::roundToInt(slider().getValue()) == velocity);
        CHECK(number().getText() == juce::String(velocity));
        CHECK(noteAt(start.track, start.step)->velocity == Velocity(velocity));
    }
    void checkCanUse(bool canUse)
    {
        CHECK(slider().isEnabled() == canUse);
        CHECK(number().isEnabled() == canUse);
    }
};

struct VelocityChange {
    std::string name;
    std::function<void(VelocityPage&)> happens;
    enum Input { pointer, arrow, accessibility } input = pointer;
};
const std::vector<VelocityChange> velocityChanges{
    {"a turn of the wheel",
     [](auto& rig) {
         rig.window.turnWheelAt(rig.slider(), rig.placeOf(60), {0.0f, -0.5f, false, false, false}, rig.time += 1000);
     }},
    {"a click", [](auto& rig) { rig.clickAt(rig.slider(), rig.placeOf(40)); }},
    {"a drag",
     [](auto& rig) {
         rig.window.pressAt(rig.slider(), rig.placeOf(rig.usual), rig.time += 1000);
         rig.window.dragTo(rig.slider(), rig.placeOf(70), rig.time += 10);
         rig.window.dragTo(rig.slider(), rig.placeOf(50), rig.time += 10);
         rig.window.releaseAt(rig.slider(), rig.placeOf(50), rig.time += 10);
     }},
    {"a double click",
     [](auto& rig) {
         rig.window.clickAt(rig.slider(), rig.placeOf(40), rig.time += 1000);
         rig.window.clickAt(rig.slider(), rig.placeOf(40), rig.time += 100);
     }},
    {"an arrow key",
     [](auto& rig) {
         rig.slider().setWantsKeyboardFocus(true); // Tab does not stop there, but a screen reader can.
         if (rig.slider().isEnabled())
             rig.slider().grabKeyboardFocus();
         rig.type(juce::KeyPress::leftKey);
         juce::Component::unfocusAllComponents();
         rig.slider().setWantsKeyboardFocus(false);
     },
     VelocityChange::arrow},
    {"a typed number",
     [](auto& rig) {
         rig.clickAt(rig.number(), rig.number().getLocalBounds().toFloat().getCentre());
         rig.typeDigits("41");
         rig.type(juce::KeyPress::returnKey);
     }},
    {"a screen reader on the slider",
     [](auto& rig) { screenReaderViewOf(rig.slider())->getValueInterface()->setValue(42); }, VelocityChange::accessibility},
    {"a number typed after a screen reader opened the field", [](auto& rig) {
         rig.openNumberByScreenReader();
         rig.typeDigits("41");
         rig.type(juce::KeyPress::returnKey);
     }, VelocityChange::accessibility}};

struct Button {
    std::string name;
    juce::String title;
};
const std::vector buttons{Button{"Clone", cloneTitle}, Button{"Select", selectTitle}};
} // namespace

TEST_CASE("Velocity dims its fill and thumb while Clone or Select waits")
{
    for (const auto& button : buttons) {
        CAPTURE(button.name);
        look::AppLookAndFeel theme;
        VelocityPage rig;
        rig.page.setLookAndFeel(&theme);
        const auto checkColours = [&](juce::Colour fill, juce::Colour thumb) {
            auto& slider = rig.slider();
            REQUIRE(slider.isShowing());
            const auto image = slider.createComponentSnapshot(slider.getLocalBounds());
            const auto centre = rig.placeOf(rig.usual).roundToInt();
            CHECK(image.getPixelAt(centre.x, centre.y + 15) == fill);
            CHECK(image.getPixelAt(centre.x, centre.y) == thumb);
        };
        checkColours(look::colour::active, look::colour::text);
        pressByScreenReader(rig, button.title);
        REQUIRE_FALSE(rig.slider().isEnabled());
        checkColours(look::colour::outline, look::colour::outline);
        rig.type(juce::KeyPress::escapeKey);
        checkColours(look::colour::active, look::colour::text);
    }
}

TEST_CASE("Velocity is disabled while Clone or Select waits, and nothing changes it until they end")
{
    for (const auto& button : buttons)
        for (const bool isPlaying : {false, true}) {
            CAPTURE(button.name);
            CAPTURE(isPlaying);
            VelocityPage rig{isPlaying};
            rig.checkCanUse(true);
            const auto stepNow = [&rig] { return rig.app.editor.undoStepNumber(); };
            const auto undoStep = stepNow();
            // A pointer press outside would dismiss the editor before we can try its disabled controls.
            pressByScreenReader(rig, button.title);
            const Waiting waiting{rig};
            rig.checkCanUse(false);
            CHECK(rig.slider().isShowing());
            CHECK(find(rig.page, "Automation").isShowing());
            CHECK_FALSE(find(rig.page, "Automation").isEnabled());
            rig.openNumberByScreenReader();
            CHECK_FALSE(rig.number().isBeingEdited());
            juce::Component::unfocusAllComponents(); // Return would press the button that has just been clicked.
            for (const auto& change : velocityChanges) {
                CAPTURE(change.name);
                if (change.input == VelocityChange::arrow && rig.workspace.isCloning())
                    continue;
                change.happens(rig);
                CHECK_FALSE(rig.number().isBeingEdited());
                CHECK(rig.app.editor.song() == rig.song);
                CHECK(stepNow() == undoStep);
                rig.checkThatItSays(rig.usual);
                rig.checkCanUse(false);
                waiting.check();
            }

            rig.type(juce::KeyPress::escapeKey);
            CHECK_FALSE(rig.workspace.isHalfDone());
            rig.checkThatItSays(rig.usual);
            rig.checkCanUse(true);
            REQUIRE(rig.slider().isShowing());
            for (const auto& change : velocityChanges) {
                CAPTURE(change.name);
                change.happens(rig);
                CHECK(rig.app.editor.song() != rig.song);
                for (auto step = stepNow(); step != undoStep; step = stepNow()) {
                    rig.workspace.undo();
                    REQUIRE(stepNow() != step);
                }
                CHECK(rig.app.editor.song() == rig.song);
                rig.checkThatItSays(rig.usual);
            }
        }
}

TEST_CASE("Velocity shows the note at the cursor when the end of Select moves the cursor to another one")
{
    VelocityPage rig;
    constexpr SlotPosition other{0, 1};
    rig.put(other.track, other.step, noteWith(64, 40));
    rig.clickButton(selectTitle);
    rig.clickSlot(other);
    CHECK(rig.number().getText() == "90");
    rig.clickButton(selectTitle);
    CHECK(rig.workspace.cursor() == other);
    CHECK(rig.number().getText() == "40");
    CHECK(rig.number().isEnabled());
}

TEST_CASE("an arrow places the copy of Clone, but not while a number is typed")
{
    constexpr SlotPosition beside{start.track, start.step + 1};
    const auto check = [&](PageWithButtons& rig, bool isPlaced) {
        const auto slots = rig.workspace.shownSlots();
        CHECK((slots.at(beside) == slots.at(start)) == isPlaced);
        CHECK(rig.workspace.isCloning() != isPlaced);
        CHECK(rig.workspace.selection() == SlotRect::single(isPlaced ? beside : start));
    };
    SUBCASE("after a click on Clone")
    {
        PageWithButtons rig;
        rig.clickButton(cloneTitle);
        rig.type(juce::KeyPress::rightKey);
        check(rig, true);
    }
    SUBCASE("after Return on Clone")
    {
        PageWithButtons rig;
        rig.pressWithReturn(cloneTitle);
        rig.type(juce::KeyPress::rightKey);
        check(rig, true);
    }
    SUBCASE("with Velocity disabled while Clone waits")
    {
        VelocityPage rig;
        rig.clickButton(cloneTitle);
        CHECK_FALSE(rig.slider().isShowing());
        rig.type(juce::KeyPress::rightKey);
        check(rig, true);
        rig.checkThatItSays(rig.usual);
    }
    SUBCASE("with a number being typed, where the arrow goes through the digits")
    {
        PageWithButtons rig;
        rig.clickButton(cloneTitle);
        rig.clickButton("Tempo");
        auto& number = find<juce::Label>(rig.page, "Tempo number");
        rig.clickAt(number, number.getLocalBounds().toFloat().getCentre());
        REQUIRE(number.isBeingEdited());
        for (const int key :
             {juce::KeyPress::rightKey, juce::KeyPress::leftKey, juce::KeyPress::upKey, juce::KeyPress::downKey})
            rig.type(key);
        CHECK(number.isBeingEdited());
        check(rig, false);
    }
}

TEST_CASE("Tab passes Velocity while Clone or Select waits")
{
    for (const auto& button : buttons) {
        CAPTURE(button.name);
        VelocityPage rig;
        // The titles of all places where Tab stops, once round the page.
        const auto stops = [&rig] {
            juce::StringArray titles;
            rig.grid.grabKeyboardFocus();
            for (int most = 500; most > 0; --most) {
                rig.type(juce::KeyPress::tabKey);
                const auto* focused = juce::Component::getCurrentlyFocusedComponent();
                REQUIRE(focused != nullptr);
                if (focused == &rig.grid)
                    return titles;
                const auto* field = dynamic_cast<const juce::TextEditor*>(focused);
                titles.add((field ? field->getParentComponent() : focused)->getTitle());
            }
            FAIL("Tab does not come round.");
            return titles;
        };
        CHECK(stops().contains("Velocity"));
        rig.clickButton(button.title);
        const auto stopsNow = stops();
        CHECK_FALSE(stopsNow.contains("Velocity number"));
        CHECK_FALSE(stopsNow.contains("Velocity"));
        CHECK_FALSE(stopsNow.contains("Undo"));
        CHECK(stopsNow.contains("Tempo"));
        CHECK(rig.workspace.isHalfDone());
        rig.type(juce::KeyPress::escapeKey);
        CHECK(stops().contains("Velocity"));
        CHECK(rig.app.editor.song() == rig.song);
    }
}

TEST_CASE("a click on Clone enters a half typed number for Velocity as a step of its own, and then Clone waits")
{
    VelocityPage rig;
    const auto undoStep = rig.app.editor.undoStepNumber();
    rig.clickAt(rig.number(), rig.number().getLocalBounds().toFloat().getCentre());
    rig.typeDigits("41");
    REQUIRE(rig.number().isBeingEdited());
    CHECK(rig.app.editor.song() == rig.song);
    rig.clickButton(cloneTitle);
    CHECK_FALSE(rig.number().isBeingEdited());
    CHECK(rig.workspace.isCloning());
    rig.checkThatItSays(41);
    rig.checkCanUse(false);

    rig.type(juce::KeyPress::escapeKey);
    CHECK_FALSE(rig.workspace.isHalfDone());
    rig.clickButton("Undo");
    CHECK(rig.app.editor.song() == rig.song);
    CHECK(rig.app.editor.undoStepNumber() == undoStep);
    rig.checkThatItSays(rig.usual);
}

TEST_CASE("a number that somebody is typing for Velocity is dropped when a screen reader presses Clone or Select")
{
    for (const auto& button : buttons) {
        CAPTURE(button.name);
        VelocityPage rig;
        rig.openNumberByScreenReader();
        rig.typeDigits("41");
        REQUIRE(rig.number().isBeingEdited());
        pressByScreenReader(rig, button.title);
        const Waiting waiting{rig};
        CHECK_FALSE(rig.number().isBeingEdited());
        rig.type(juce::KeyPress::returnKey);
        waiting.check();
        rig.type(juce::KeyPress::escapeKey);
        CHECK_FALSE(rig.workspace.isHalfDone());
        CHECK(rig.app.editor.song() == rig.song);
        rig.checkThatItSays(rig.usual);
    }
}

TEST_CASE("a second finger on Clone or Select stops a drag of Velocity, and the next drag is a step of its own")
{
    for (const auto& button : buttons) {
        CAPTURE(button.name);
        VelocityPage rig;
        rig.window.pressAt(rig.slider(), rig.placeOf(rig.usual), rig.time += 1000);
        rig.window.dragTo(rig.slider(), rig.placeOf(70), rig.time += 10);
        const Song dragged = rig.app.editor.song();
        REQUIRE(dragged != rig.song);
        rig.touchButton(button.title);
        const Waiting waiting{rig};
        rig.window.dragTo(rig.slider(), rig.placeOf(50), rig.time += 10);
        rig.window.releaseAt(rig.slider(), rig.placeOf(50), rig.time += 10);
        CHECK(rig.app.editor.song() == dragged);
        waiting.check();
        rig.type(juce::KeyPress::escapeKey);
        CHECK(rig.app.editor.song() == dragged);

        if (!rig.slider().isShowing())
            rig.clickButton("Velocity");
        rig.window.pressAt(rig.slider(), rig.placeOf(40), rig.time += 1000);
        rig.window.releaseAt(rig.slider(), rig.placeOf(30), rig.time += 10);
        CHECK(rig.app.editor.song() != dragged);
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == dragged);
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == rig.song);
    }
}

namespace {
struct TempoPage : PageWithButtons {
    explicit TempoPage(bool isPlaying)
    {
        workspace.select(SlotRect::single(start));
        if (isPlaying)
            play(*this);
    }

    juce::Slider& slider() { return find<juce::Slider>(page, "Tempo"); }
    juce::Label& number() { return find<juce::Label>(page, "Tempo number"); }

    void hold()
    {
        clickButton("Tempo");
        REQUIRE(slider().isShowing());
        window.press(slider(), time += 5000);
    }
    void pull(int fromStart)
    {
        window.press(slider(), time += 10, {0, -fromStart});
        settle();
    }
    void letGo(int fromStart)
    {
        window.release(slider(), time += 10, {0, -fromStart});
        settle();
    }
    void settle()
    {
        deliverMessages();
        deliverChanges();
    }
    void undo()
    {
        workspace.undo();
        settle();
    }
    const Song& now() const { return app.editor.song(); }
};
} // namespace

TEST_CASE("while Clone or Select waits, Tempo can be dragged and typed, and neither of them ends it")
{
    const DoubleClickTime distinctClicks{0};
    for (const auto& button : buttons)
        for (const bool isPlaying : {false, true}) {
            CAPTURE(button.name);
            CAPTURE(isPlaying);
            TempoPage rig{isPlaying};
            rig.clickButton(button.title);
            const Waiting waiting{rig};
            rig.hold();
            for (const int distance : {-10, -20, -30})
                rig.pull(distance);
            rig.letGo(-30);
            const Song dragged = rig.now();
            CHECK(dragged != rig.song);
            waiting.check();

            rig.number().setText("55", juce::sendNotificationSync);
            rig.settle();
            const Song typed = rig.now();
            CHECK(typed.tempo == Tempo{55});
            waiting.check();

            rig.number().showEditor();
            REQUIRE(rig.number().getCurrentTextEditor() != nullptr);
            rig.number().getCurrentTextEditor()->setText("66");
            rig.type(juce::KeyPress::escapeKey);
            CHECK_FALSE(rig.number().isBeingEdited());
            CHECK(rig.now() == typed);
            waiting.check(); // That Escape was for the field.

            rig.workspace.cancelHalfDone();
            rig.undo();
            CHECK(rig.now() == dragged);
            rig.undo();
            CHECK(rig.now() == rig.song);
        }
}

TEST_CASE("a second finger places the copy of Clone while a hand moves Tempo, which goes on after that")
{
    constexpr SlotPosition other{8, 17};
    for (const bool isPlaying : {false, true}) {
        CAPTURE(isPlaying);
        TempoPage rig{isPlaying};
        rig.clickButton(cloneTitle);
        rig.hold();
        rig.pull(-20);
        const Song moved = rig.now();
        REQUIRE(moved != rig.song);

        rig.window.clickAt(rig.grid, rig.centreOf(other), rig.time += 10, PageWithButtons::pen);
        rig.settle();
        CHECK_FALSE(rig.workspace.isHalfDone());
        REQUIRE(rig.noteAt(other.track, other.step) != nullptr);
        const Song placed = rig.now();
        rig.pull(-40);
        rig.letGo(-40);
        CHECK(rig.now() != placed);

        for (const auto& earlier : {placed, moved, rig.song}) {
            rig.undo();
            CHECK(rig.now() == earlier);
        }
        CHECK(rig.workspace.isPlaying() == isPlaying);
    }
}
