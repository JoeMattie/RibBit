// Another song comes into view while a hand holds something. That was meant for the song before.

#include "PageWithButtons.h"

#include <doctest/doctest.h>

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

} // namespace

TEST_CASE("a button that is held when another song comes into view does nothing there until its next press")
{
    using Source = juce::MouseInputSource::InputSourceType;
    for (const Source source : {Source::mouse, PageWithButtons::pen}) {
        for (const char* title : {"Paste", "Clear", "Play", "Faster", "Clone", "Next instrument"}) {
            CAPTURE(title);
            CAPTURE(source == Source::mouse);
            TwoOnPage rig;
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

TEST_CASE("a key that is held on a button when another song comes into view does nothing there until its next press")
{
    TwoOnPage rig;
    auto& button = find(rig.page, "Faster");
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
