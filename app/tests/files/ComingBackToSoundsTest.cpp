#include "PageBehind.h"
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
        press("Bass");
        press("Drum");
        REQUIRE_FALSE(hasReplaced());
    }

    void press(const juce::String& text) { click(placeOf(button(text))); }
    void warn(const juce::String& warning)
    {
        press(warning == replace ? "Save as" : "Delete");
        REQUIRE(button(warning).isShowing());
    }

    juce::Component* focused() const { return juce::Component::getCurrentlyFocusedComponent(); }
    void mouseGoesDown(const juce::String& text) { window.press(button(text), time += 5000); }
    void mouseGoesUp(const juce::String& text)
    {
        window.release(button(text), time += 5000);
        settle();
    }
    void pressByScreenReader(const juce::String& text)
    {
        const auto handler = static_cast<juce::Component&>(button(text)).createAccessibilityHandler();
        REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::press));
        settle();
    }
    void tabTo(const juce::Component& part, juce::ModifierKeys with = {})
    {
        for (int times = 0; times < 60 && focused() != &part; ++times)
            type(juce::KeyPress{juce::KeyPress::tabKey, with, 0});
        REQUIRE(focused() == &part);
    }

    bool hasDeleted() const { return app.ownPresets.all().empty(); }
    bool hasReplaced() const { return !hasDeleted() && app.ownPresets.all().front().sound.isDrum; }
};

// The name of a new sound is typed, and Tab has led to Save. Then another copy of the app keeps a sound of that name.
struct NameTakenElsewhere : SoundPageBehind {
    NameTakenElsewhere() : SoundPageBehind(true)
    {
        press("Save as");
        REQUIRE(focused() == &nameField());
        nameField().selectAll();
        type("Lead");
        tabTo(button("Save"));
    }

    juce::TextEditor& nameField() { return test::find<juce::TextEditor>(page, "Name of the sound"); }
    void otherCopySaves()
    {
        REQUIRE(app.ownPresets.save({{.name = "Lead", .isDrum = false, .controls = {}}}).ok());
        app.ownPresets.changes.sendChangeMessage(); // As when the files have been read.
        settle();
        REQUIRE(button(replace).isShowing());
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
                CHECK(before == &rig.button("Show controls")); // Where the click on Delete has led it.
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
                rig.button("Show controls").grabKeyboardFocus();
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
            CHECK(rig.focused() == &rig.button("Show controls"));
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
    rig.tabTo(rig.button(reallyDelete), juce::ModifierKeys::shiftModifier);
    rig.goBehind(); // Does not change where somebody has gone.
    rig.comeInFront();
    rig.hearOfFocus();
    CHECK(rig.button(reallyDelete).hasKeyboardFocus(false));
    rig.waitUntilAnswersCount();
    rig.returnGoesDown();
    CHECK(rig.hasDeleted());
}

TEST_CASE("Return never replaces a sound that came from elsewhere while Save had the keyboard")
{
    for (const bool isBehind : {false, true}) {
        CAPTURE(isBehind);
        NameTakenElsewhere rig;
        if (isBehind)
            rig.goBehind();
        rig.otherCopySaves();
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
