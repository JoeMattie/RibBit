// Another song comes into view while a hand holds something. That was meant for the song before.

#include "PageWithButtons.h"

#include <doctest/doctest.h>

#include <array>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Two songs with the same notes, so that every button that can be pressed in one of them can be pressed in the other.
struct TwoOnPage : PageWithButtons {
    TwoOnPage()
    {
        workspace.tapSlot({4, 9});
        workspace.copy();
        workspace.tapSlot(start); // Another note, so that Paste changes something.
        deliverMessages();
    }

    void change()
    {
        workspace.swapSong(other);
        deliverMessages();
    }

    /// Whatever the buttons of these tests change.
    struct Seen {
        Song song;
        bool isPlaying;
        InstrumentNumber instrument;
        bool operator==(const Seen&) const = default;
    };
    Seen seen() const { return {app.editor.song(), workspace.isPlaying(), workspace.instrument()}; }

    void keyDown(int keyCode)
    {
        window.getPeer()->handleKeyPress(juce::KeyPress{keyCode});
        deliverMessages();
    }
    void keyUp()
    {
        window.getPeer()->handleKeyUpOrDown(false);
        deliverMessages();
    }

    SongAside other{app.editor.song()};
};

/// Two long songs, both in the middle, so that every button that repeats can go on for a while in each of them.
struct TwoLongOnPage : PageWithButtons {
    TwoLongOnPage()
    {
        clickButton("Tempo");
        for (int opened = 0; opened < 2; ++opened) {
            open();
            change();
        }
    }

    void open()
    {
        constexpr int columns = 400;
        const Pattern pattern{.id = patternWithNumber(100)};
        Song longSong = songOf(pattern);
        longSong.order = inFirstRow(std::vector<PatternId>(columns, pattern.id));
        REQUIRE(workspace.openSong(longSong).ok());
        workspace.goToSlot({columns / 2, 0});
        deliverMessages();
    }

    void change()
    {
        workspace.swapSong(other);
        deliverMessages();
    }

    /// Counts the clicks of this button from now on, also those that change nothing.
    juce::Button& watch(const char* title)
    {
        auto& button = find(page, title);
        button.onClick = [this, click = button.onClick] {
            ++clicks;
            click();
        };
        return button;
    }

    /// Whether the held button clicks again and again by itself. A busy computer can be late with it.
    bool repeats()
    {
        const int enough = clicks + 2;
        for (int waited = 0; waited < longestWait && clicks < enough; ++waited)
            waitForTimers(10);
        return clicks >= enough;
    }

    /// How often it clicks in a time that is long enough for each of these buttons to repeat.
    int clicksMeanwhile()
    {
        const int before = clicks;
        bool isOver = false;
        juce::TimedCallback end{[&isOver] { isOver = true; }};
        end.startTimer(300); // The arrows for the pages are the slowest, with 200.
        for (int waited = 0; waited < longestWait && !isOver; ++waited)
            waitForTimers(10);
        REQUIRE(isOver);
        return clicks - before;
    }

    static constexpr int longestWait = 500; // Times 10 milliseconds.
    int clicks = 0;
    SongAside other;
};

constexpr std::array thatRepeat{"Tempo down", "Tempo up"};

} // namespace

TEST_CASE("a button that is held when another song comes into view does nothing there until its next press")
{
    using Source = juce::MouseInputSource::InputSourceType;
    for (const Source source : {Source::mouse, PageWithButtons::pen}) {
        for (const char* title : {"Paste", "Delete notes", "Play", "Tempo up", "Clone", "Next instrument"}) {
            CAPTURE(juce::String{title});
            CAPTURE(source == Source::mouse);
            TwoOnPage rig;
            if (juce::String{title} == "Tempo up")
                rig.clickButton("Tempo");
            if (juce::String{title} == "Paste")
                rig.clickButton("Edit");
            if (juce::String{title} == "Clone")
                rig.clickAt(find<juce::Component>(rig.page, "Song"), {42, 22});
            auto& button = find(rig.page, title);
            REQUIRE(button.isEnabled());
            const auto middle = button.getLocalBounds().toFloat().getCentre();
            rig.window.pressAt(button, middle, rig.time += 1000, source);
            deliverMessages();
            REQUIRE(button.isDown());
            const auto left = rig.seen();
            rig.change();
            const auto untouched = rig.seen();
            CHECK_FALSE(button.isDown());
            rig.window.dragTo(button, middle.translated(2, 1), rig.time += 100, source);
            rig.window.releaseAt(button, middle.translated(2, 1), rig.time += 100, source);
            deliverMessages();
            CHECK(rig.seen() == untouched);

            rig.window.clickAt(button, middle, rig.time += 1000, source);
            deliverMessages();
            CHECK_FALSE(rig.seen() == untouched);
            rig.change();
            CHECK(rig.app.editor.song() == left.song);
        }
    }
}

TEST_CASE("a button that repeats stops at another song until its next press, also when a second finger taps it there")
{
    for (const char* title : thatRepeat) {
        CAPTURE(juce::String{title});
        TwoLongOnPage rig;
        auto& button = rig.watch(title);
        REQUIRE(button.isEnabled());
        rig.window.press(button, rig.time += 1000);
        REQUIRE(rig.repeats());

        rig.change();
        REQUIRE(button.isEnabled());
        const Song untouched = rig.app.editor.song();
        rig.clicks = 0;
        rig.touchButton(title); // The mouse holds it all the while.
        CHECK(rig.clicksMeanwhile() == 0);
        CHECK(rig.app.editor.song() == untouched);
        rig.change();
        CHECK(rig.clicksMeanwhile() == 0);

        rig.window.release(button, rig.time += 1000);
        deliverMessages();
        CHECK(rig.clicks == 0);
        rig.clickButton(title);
        CHECK(rig.clicks == 1);
    }
}

TEST_CASE("a button that repeats stops at a song that is opened until its next press")
{
    for (const char* title : thatRepeat) {
        CAPTURE(juce::String{title});
        TwoLongOnPage rig;
        auto& button = rig.watch(title);
        rig.window.press(button, rig.time += 1000);
        REQUIRE(rig.repeats());

        rig.open();
        REQUIRE(button.isEnabled());
        rig.clicks = 0;
        CHECK(rig.clicksMeanwhile() == 0);
        rig.window.release(button, rig.time += 1000);
        deliverMessages();
        CHECK(rig.clicks == 0);
        rig.clickButton(title);
        CHECK(rig.clicks == 1);
    }
}

TEST_CASE("a key that is held on a button when another song comes into view does nothing there until its next press")
{
    TwoOnPage rig;
    rig.clickButton("Tempo");
    auto& button = find(rig.page, "Tempo up");
    button.grabKeyboardFocus();
    deliverMessages();
    REQUIRE(button.hasKeyboardFocus(false));
    rig.keyDown(juce::KeyPress::returnKey);
    rig.keyDown(juce::KeyPress::returnKey); // The system repeats it.
    REQUIRE(rig.app.editor.song().tempo == Tempo{122});
    rig.change();
    rig.keyDown(juce::KeyPress::returnKey);
    rig.keyDown(juce::KeyPress::returnKey);
    CHECK(rig.app.editor.song().tempo == Tempo{120});
    rig.keyUp();
    rig.keyDown(juce::KeyPress::returnKey);
    rig.keyUp();
    CHECK(rig.app.editor.song().tempo == Tempo{121});
}
