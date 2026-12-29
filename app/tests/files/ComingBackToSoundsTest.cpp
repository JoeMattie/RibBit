#include "PageBehind.h"
#include "shell/Drawer.h"
#include "synth/SynthPage.h"

using namespace iconsequence;
using AskingBehind = test::HiddenWindow::AskingBehind;

namespace {
constexpr auto replace = "Replace";
constexpr auto reallyDelete = "Really delete?";

// The sound page. The open instrument has the own sound Bass, and is a drum by now, unlike the one that was kept.
struct SoundPageBehind : test::PageBehind {
    explicit SoundPageBehind(bool hasFocus, AskingBehind asking = AskingBehind::doesNothing)
        : PageBehind(asking, hasFocus)
    {
        REQUIRE(app.ownPresets.save({{.name = "Bass", .isDrum = false, .controls = {}}}).ok());
        press("Edit");
        test::partOf<SynthPage>(page)->show(SynthPage::Shows::sounds);
        settle();
        press("Custom 1");
        press("Bass");
        press("Drum");
        REQUIRE_FALSE(hasReplaced());
    }

    void press(const juce::String& text) { click(placeOf(button(text))); }
    void startSaving() // Where Bass is.
    {
        press("Save as");
        press("Custom 1");
    }
    // The row of the instrument, behind the panel, has a button of that name too.
    juce::Button& editInList() { return test::PageRig::button(*test::partOf<SoundList>(page), "Edit"); }
    void warn(const juce::String& warning)
    {
        if (warning == replace) {
            startSaving();
            nameField().setText("Bass"); // Without the keyboard, which nothing has in some of the tests.
            settle();
        } else {
            press("Delete");
        }
        REQUIRE(button(warning).isShowing());
    }

    juce::Component* focused() const { return juce::Component::getCurrentlyFocusedComponent(); }
    juce::TextEditor& nameField() { return test::find<juce::TextEditor>(page, "Name of the sound"); }
    void typeName(const juce::String& name)
    {
        REQUIRE(focused() == &nameField());
        nameField().selectAll();
        type(name);
    }
    void mouseGoesDown(const juce::String& text) { window.press(button(text), time += 5000); }
    void mouseGoesUp(const juce::String& text)
    {
        window.release(button(text), time += 5000);
        settle();
    }
    void pressByScreenReader(const juce::String& text) { pressByScreenReader(button(text)); }
    void pressByScreenReader(juce::Component& part)
    {
        const auto handler = part.createAccessibilityHandler();
        REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::press));
        settle();
    }
    void tabTo(const juce::Component& part, juce::ModifierKeys with = {})
    {
        for (int times = 0; times < 60 && focused() != &part; ++times)
            type(juce::KeyPress{juce::KeyPress::tabKey, with, 0});
        REQUIRE(focused() == &part);
    }

    void minimise()
    {
        goBehind();
        window.isMinimised = true;
    }
    void restore()
    {
        window.isMinimised = false;
        comeInFront();
        hearOfFocus();
    }

    // The app stays in front, but the keyboard is in the window of the system.
    void openAndCancelFileWindow()
    {
        type(juce::KeyPress{'s', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0});
        REQUIRE(windows->isOpen());
        window.loseFocus();
        settle();
        windows->cancel();
        window.regainFocus();
        settle();
    }

    // The panel covers the button, but a screen reader reaches it. The drawer takes the keyboard, and closing gives it
    // back.
    void openOptions()
    {
        pressByScreenReader(test::find<juce::Button>(page, "Options"));
        REQUIRE(isOptionsOpen());
    }
    void closeOptions()
    {
        type(juce::KeyPress{juce::KeyPress::escapeKey});
        REQUIRE_FALSE(isOptionsOpen());
    }
    bool isOptionsOpen() { return test::partOf<Drawer>(page) != nullptr; }
    bool isInPanel() { return test::partOf<LargePanel>(page)->hasKeyboardFocus(true); }

    bool hasDeleted() const { return app.ownPresets.all().empty(); }
    bool hasReplaced() const { return !hasDeleted() && app.ownPresets.all().front().sound.isDrum; }
};

// The name of a new sound is typed, and Tab has led to Save. The app has not read the own sound of that name yet, as
// right after the start.
struct NameBeforeReading : SoundPageBehind {
    NameBeforeReading() : SoundPageBehind(true)
    {
        startSaving();
        typeName("Lead");
        tabTo(button("Save"));
    }

    void readingEnds()
    {
        REQUIRE(app.ownPresets.save({{.name = "Lead", .isDrum = false, .controls = {}}}).ok());
        app.ownPresets.changes.sendChangeMessage(); // As the app does then.
        settle();
        REQUIRE(button(replace).isVisible());
    }
    void soundGoesAgain()
    {
        REQUIRE(app.ownPresets.remove(app.ownPresets.all().back().id()).ok());
        app.ownPresets.changes.sendChangeMessage();
        settle();
        REQUIRE(button("Save").isVisible());
    }
    bool hasReplacedLead() const
    {
        const auto& all = app.ownPresets.all();
        REQUIRE(all.size() == 2);
        return all.back().sound.isDrum;
    }
};
} // namespace

TEST_CASE("a click that brings the window back never presses Replace or Really delete? on the sound page")
{
    for (const juce::String warning : {replace, reallyDelete})
        for (const bool isSomethingFocused : {true, false})
            for (const bool isClickFirst : {true, false}) { // As on Windows.
                CAPTURE(warning);
                CAPTURE(isSomethingFocused);
                CAPTURE(isClickFirst);
                SoundPageBehind rig{isSomethingFocused};
                rig.warn(warning);
                rig.goBehind();
                rig.waitUntilAnswersCount();
                rig.comeInFront();
                if (!isClickFirst)
                    rig.hearOfFocus();
                rig.press(warning);
                if (isClickFirst)
                    rig.hearOfFocus();
                CHECK_FALSE(rig.hasReplaced());
                CHECK_FALSE(rig.hasDeleted());
                if (rig.hasReplaced() || rig.hasDeleted())
                    continue;

                rig.waitUntilAnswersCount();
                rig.press(warning);
                CHECK(rig.hasReplaced() == (warning == replace));
                CHECK(rig.hasDeleted() == (warning == reallyDelete));
            }
}

TEST_CASE("a Return that is held since before the window came back never presses Replace or Really delete?")
{
    for (const juce::String warning : {replace, reallyDelete}) {
        CAPTURE(warning);
        SoundPageBehind rig{true};
        rig.warn(warning);
        rig.button(warning).grabKeyboardFocus();
        rig.goBehind();
        rig.waitUntilAnswersCount();
        rig.comeInFront();
        rig.hearOfFocus();
        REQUIRE(rig.button(warning).hasKeyboardFocus(false));
        for (int repeat = 0; repeat < 3; ++repeat)
            rig.returnGoesDown();
        CHECK_FALSE(rig.hasReplaced());
        CHECK_FALSE(rig.hasDeleted());
        if (rig.hasReplaced() || rig.hasDeleted())
            continue;

        rig.returnGoesUp();
        rig.waitUntilAnswersCount();
        rig.returnGoesDown();
        CHECK(rig.hasReplaced() == (warning == replace));
        CHECK(rig.hasDeleted() == (warning == reallyDelete));
    }
}

TEST_CASE("a click between the buttons at the right of the list leaves the keyboard where it was")
{
    SoundPageBehind rig{true};
    rig.press("Custom 1");
    const auto* before = rig.focused();
    REQUIRE(before == &rig.button("Custom 1"));
    auto& edit = rig.editInList();
    const auto below = rig.page.getLocalPoint(
        &edit, juce::Point{edit.getWidth() / 2, edit.getHeight() + ButtonShelf::gapBetweenButtons / 2});
    REQUIRE(dynamic_cast<ListSide*>(rig.page.getComponentAt(below)) != nullptr);
    rig.click(below);
    CHECK(rig.focused() == before);
}

TEST_CASE("after a click on Replace or Really delete? that did not count, Return does what it did before the click")
{
    for (const juce::String warning : {replace, reallyDelete})
        for (const bool wasBehind : {true, false}) {
            CAPTURE(warning);
            CAPTURE(wasBehind);
            SoundPageBehind rig{true};
            rig.warn(warning);
            const auto* before = juce::Component::getCurrentlyFocusedComponent();
            REQUIRE(before != nullptr);
            if (warning == reallyDelete)
                CHECK(before == &rig.editInList()); // Where the click on Delete has led it.
            else
                CHECK(dynamic_cast<const juce::TextEditor*>(before) != nullptr);
            if (wasBehind) {
                rig.goBehind();
                rig.waitUntilAnswersCount();
                rig.comeInFront();
                rig.hearOfFocus();
            }
            rig.press(warning);
            CHECK(juce::Component::getCurrentlyFocusedComponent() == before);
            rig.waitUntilAnswersCount();
            rig.returnGoesDown();
            CHECK_FALSE(rig.hasReplaced());
            CHECK_FALSE(rig.hasDeleted());
        }
}

TEST_CASE("Return never answers Really delete? that came up while another window was in front")
{
    enum class Press { mouseHeldSinceBefore, screenReader };
    enum class Back { focusFirst, clickFirst, clickBeforeTheWindow, focusAskedForBehind };
    for (const auto press : {Press::mouseHeldSinceBefore, Press::screenReader})
        for (const auto back :
             {Back::focusFirst, Back::clickFirst, Back::clickBeforeTheWindow, Back::focusAskedForBehind}) {
            CAPTURE(static_cast<int>(press));
            CAPTURE(static_cast<int>(back));
            const auto isTold = back == Back::focusAskedForBehind;
            SoundPageBehind rig{true, isTold ? AskingBehind::isTold : AskingBehind::doesNothing};
            if (press == Press::mouseHeldSinceBefore)
                rig.mouseGoesDown("Delete");
            else
                rig.tabTo(rig.button("Delete"));
            REQUIRE(rig.button("Delete").hasKeyboardFocus(false));
            rig.goBehind();
            if (press == Press::mouseHeldSinceBefore)
                rig.mouseGoesUp("Delete");
            else
                rig.pressByScreenReader("Delete");
            REQUIRE(rig.button(reallyDelete).isShowing());

            if (isTold) {
                rig.editInList().grabKeyboardFocus();
                rig.settle();
                REQUIRE(rig.button(reallyDelete).hasKeyboardFocus(false)); // JUCE says so already.
            }
            if (back == Back::clickBeforeTheWindow)
                rig.press(reallyDelete);
            rig.comeInFront();
            if (back == Back::clickFirst)
                rig.press(reallyDelete);
            if (isTold)
                rig.wait(150); // The app has to look for itself.
            else
                rig.hearOfFocus();
            rig.waitUntilAnswersCount();
            REQUIRE(rig.button(reallyDelete).isShowing());
            CHECK(rig.focused() == &rig.editInList());
            rig.returnGoesDown();
            CHECK_FALSE(rig.hasDeleted());
        }
}

TEST_CASE("Return answers Really delete? that came up behind another window once somebody has gone there with Tab")
{
    SoundPageBehind rig{true};
    rig.mouseGoesDown("Delete");
    rig.goBehind();
    rig.mouseGoesUp("Delete");
    rig.comeInFront();
    rig.hearOfFocus();
    rig.tabTo(rig.button(reallyDelete));
    rig.goBehind(); // Does not change where somebody has gone.
    rig.comeInFront();
    rig.hearOfFocus();
    CHECK(rig.button(reallyDelete).hasKeyboardFocus(false));
    rig.waitUntilAnswersCount();
    rig.returnGoesDown();
    CHECK(rig.hasDeleted());
}

TEST_CASE("Return never replaces a sound that was only read once Save had the keyboard")
{
    for (const bool isBehind : {false, true}) {
        CAPTURE(isBehind);
        NameBeforeReading rig;
        if (isBehind)
            rig.goBehind();
        rig.readingEnds();
        if (isBehind) {
            rig.comeInFront();
            rig.hearOfFocus();
        }
        rig.waitUntilAnswersCount();
        CHECK(rig.focused() == &rig.nameField());
        rig.returnGoesDown();
        CHECK_FALSE(rig.hasReplacedLead());
        if (rig.hasReplacedLead())
            continue;

        rig.returnGoesUp();
        rig.tabTo(rig.button(replace));
        rig.waitUntilAnswersCount();
        rig.returnGoesDown();
        CHECK(rig.hasReplacedLead());
    }
}

TEST_CASE("Return never answers Really delete? that came up while the window was minimised")
{
    for (const bool isByMouse : {true, false}) {
        CAPTURE(isByMouse);
        SoundPageBehind rig{true};
        if (isByMouse)
            rig.mouseGoesDown("Delete");
        else
            rig.tabTo(rig.button("Delete"));
        rig.minimise();
        if (isByMouse)
            rig.mouseGoesUp("Delete");
        else
            rig.pressByScreenReader("Delete");
        rig.restore();
        REQUIRE(rig.button(reallyDelete).isShowing());
        rig.waitUntilAnswersCount();
        CHECK(rig.focused() == &rig.editInList());
        rig.returnGoesDown();
        CHECK_FALSE(rig.hasDeleted());
    }
}

// Nobody knows yet whether Windows ever leaves it there.
TEST_CASE("Return never answers Really delete? that came up in a minimised window that still has the keyboard")
{
    for (const bool isToldOfFocus : {false, true}) {
        CAPTURE(isToldOfFocus);
        SoundPageBehind rig{true};
        rig.tabTo(rig.button("Delete"));
        rig.window.isMinimised = true;
        rig.pressByScreenReader("Delete");
        rig.window.isMinimised = false;
        if (isToldOfFocus)
            rig.hearOfFocus();
        REQUIRE(rig.button(reallyDelete).isShowing());
        rig.waitUntilAnswersCount();
        CHECK_FALSE(rig.button(reallyDelete).hasKeyboardFocus(false));
        rig.returnGoesDown();
        CHECK_FALSE(rig.hasDeleted());
    }
}

TEST_CASE("Return never replaces a sound that was only read while the window was minimised")
{
    for (const bool wasOnSave : {true, false}) {
        CAPTURE(wasOnSave);
        NameBeforeReading rig;
        auto& cancel = test::PageRig::button(*rig.nameField().getParentComponent(), "Cancel");
        if (!wasOnSave)
            rig.tabTo(cancel);
        rig.minimise();
        rig.readingEnds();
        rig.restore();
        rig.waitUntilAnswersCount();
        if (wasOnSave) {
            CHECK(rig.focused() == &rig.nameField());
            rig.returnGoesDown();
            CHECK_FALSE(rig.hasReplacedLead());
            if (rig.hasReplacedLead())
                continue;
            rig.returnGoesUp();
        } else {
            CHECK(rig.focused() == &cancel); // Only Replace loses it.
        }

        // Somebody goes there, and that counts.
        rig.tabTo(rig.button(replace), wasOnSave ? juce::ModifierKeys{} : juce::ModifierKeys::shiftModifier);
        rig.waitUntilAnswersCount();
        rig.returnGoesDown();
        CHECK(rig.hasReplacedLead());
    }
}

TEST_CASE("the keyboard is back on Save when the sound of that name came and went while the window was minimised")
{
    NameBeforeReading rig;
    rig.minimise();
    rig.readingEnds();
    rig.soundGoesAgain();
    rig.restore();
    CHECK(rig.focused() == &rig.button("Save"));
}

// JUCE gives the keyboard to the part that had it when the window went behind. When nothing has it the next time, that
// is still the part of the time before.
TEST_CASE("Return never answers a button only because it had the keyboard when the window went behind some time ago")
{
    for (const juce::String warning : {replace, reallyDelete})
        for (const bool isFileWindow : {false, true}) {
            CAPTURE(warning);
            CAPTURE(isFileWindow);
            SoundPageBehind rig{true};
            rig.put(0, 0, Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}});
            const auto goAndComeBack = [&rig, isFileWindow] {
                if (isFileWindow)
                    return rig.openAndCancelFileWindow();
                rig.goBehind();
                rig.comeInFront();
                rig.hearOfFocus();
            };
            if (warning == replace) {
                rig.startSaving();
                rig.typeName("Lead");
            }
            auto& button = rig.button(warning == replace ? "Save" : "Delete");
            rig.tabTo(button);
            goAndComeBack();
            REQUIRE(rig.focused() == &button);

            if (warning == replace) {
                rig.tabTo(rig.nameField(), juce::ModifierKeys::shiftModifier);
                rig.typeName("Bass");
            } else {
                rig.press("Delete");
            }
            REQUIRE(&rig.button(warning) == &button);
            auto& setNotes = rig.button("Set notes");
            rig.tabTo(setNotes, juce::ModifierKeys::shiftModifier);
            rig.type(juce::KeyPress{juce::KeyPress::rightKey}); // Away from the note, so the button goes grey.
            REQUIRE_FALSE(setNotes.isEnabled());
            REQUIRE(rig.focused() == nullptr);
            rig.isSomethingFocused = false;
            goAndComeBack();
            rig.waitUntilAnswersCount();
            REQUIRE(&rig.button(warning) == &button);
            if (warning == replace)
                CHECK(rig.focused() == &rig.nameField());
            else
                CHECK(rig.focused() == &rig.editInList());
            rig.returnGoesDown();
            CHECK_FALSE(rig.hasReplaced());
            CHECK_FALSE(rig.hasDeleted());
        }
}

TEST_CASE("Return never replaces a sound that was only read while Options lay over Save")
{
    NameBeforeReading rig;
    rig.openOptions();
    rig.readingEnds();
    rig.closeOptions();
    CHECK_FALSE(rig.button(replace).hasKeyboardFocus(false));
    CHECK(rig.isInPanel());
    rig.waitUntilAnswersCount();
    rig.returnGoesDown();
    CHECK_FALSE(rig.hasReplacedLead());
    if (rig.hasReplacedLead())
        return;

    rig.returnGoesUp();
    rig.tabTo(rig.button(replace));
    rig.waitUntilAnswersCount();
    rig.returnGoesDown();
    CHECK(rig.hasReplacedLead());
}

TEST_CASE("Return never answers Really delete? that came up while Options lay over it")
{
    SoundPageBehind rig{true};
    rig.tabTo(rig.button("Delete"));
    rig.openOptions();
    rig.pressByScreenReader("Delete");
    REQUIRE(rig.button(reallyDelete).isShowing());
    rig.closeOptions();
    CHECK_FALSE(rig.button(reallyDelete).hasKeyboardFocus(false));
    CHECK(rig.isInPanel());
    rig.waitUntilAnswersCount();
    REQUIRE(rig.button(reallyDelete).isShowing());
    rig.returnGoesDown();
    CHECK_FALSE(rig.hasDeleted());
}

TEST_CASE("Return never answers after Options, also when somebody had gone to the question before")
{
    for (const juce::String warning : {replace, reallyDelete}) {
        CAPTURE(warning);
        SoundPageBehind rig{true};
        rig.warn(warning);
        rig.tabTo(rig.button(warning));
        rig.openOptions();
        rig.closeOptions();
        CHECK_FALSE(rig.button(warning).hasKeyboardFocus(false));
        CHECK(rig.isInPanel());
        rig.waitUntilAnswersCount();
        REQUIRE(rig.button(warning).isShowing());
        rig.returnGoesDown();
        CHECK_FALSE(rig.hasReplaced());
        CHECK_FALSE(rig.hasDeleted());
    }
}

TEST_CASE("after Options, the keyboard is back on Save and Delete when they do not warn")
{
    NameBeforeReading naming;
    naming.openOptions();
    naming.closeOptions();
    CHECK(naming.button("Save").hasKeyboardFocus(false));

    SoundPageBehind sounds{true};
    sounds.tabTo(sounds.button("Delete"));
    sounds.openOptions();
    sounds.closeOptions();
    CHECK(sounds.button("Delete").hasKeyboardFocus(false));
}
