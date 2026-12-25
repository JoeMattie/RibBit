#include "PageBehind.h"
#include "synth/SynthPage.h"

using namespace iconsequence;
using AskingBehind = test::HiddenWindow::AskingBehind;

namespace {
constexpr auto replace = "Replace";
constexpr auto reallyDelete = "Really delete?";

// The sound page. The open instrument has the own sound Bass, and is a drum by now, unlike the one that was kept.
struct SoundPageBehind : test::PageBehind {
    explicit SoundPageBehind(bool hasFocus) : PageBehind(AskingBehind::doesNothing, hasFocus)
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

    bool hasDeleted() const { return app.ownPresets.all().empty(); }
    bool hasReplaced() const { return !hasDeleted() && app.ownPresets.all().front().sound.isDrum; }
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
