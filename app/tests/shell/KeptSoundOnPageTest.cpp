// The button Reverse with the kept sound.

#include "PageWithButtons.h"
#include "../ButtonLook.h"
#include "controls/ReverseButton.h"

#include <array>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr std::array everyMode{Reverse::off, Reverse::notes, Reverse::sound};

Reverse afterTap(Reverse before)
{
    return before == Reverse::off ? Reverse::notes : Reverse::off;
}
Reverse afterHold(Reverse before)
{
    return before == Reverse::sound ? Reverse::notes : Reverse::sound;
}

struct Page : PageWithButtons {
    explicit Page(Reverse mode = Reverse::off)
    {
        app.toggles.set(Toggle::playFromPatternStart, false);
        workspace.setReverse(mode);
        run(1);
        deliverMessages();
    }

    void press(juce::int64 afterLast)
    {
        window.press(button, time += afterLast);
        deliverMessages();
    }
    void letGo()
    {
        window.release(button, time + 50);
        deliverMessages();
    }
    /// Its time counts from when the finger last came down.
    void tap(juce::int64 afterLast = 10'000)
    {
        press(afterLast);
        letGo();
    }
    Reverse now() const { return workspace.reverse(); }

    ReverseButton& button = find<ReverseButton>(page, "Reverse");
    const int quickly = juce::MouseEvent::getDoubleClickTimeout() - 1;
};

} // namespace

TEST_CASE("a click on Reverse acts when it is let go, and switches off each state")
{
    for (const auto mode : everyMode) {
        CAPTURE(static_cast<int>(mode));
        Page rig(mode);
        rig.press(10'000);
        letTimeGoBy(ReverseButton::millisecondsToHold / 2);
        CHECK(rig.now() == mode);
        rig.letGo();
        CHECK(rig.now() == afterTap(mode));
        letTimeGoBy(2 * ReverseButton::millisecondsToHold);
        CHECK(rig.now() == afterTap(mode));
        rig.tap(rig.quickly + 1); // Too late for a double tap.
        CHECK(rig.now() == afterTap(afterTap(mode)));
    }
}

TEST_CASE("the button changes to the kept sound in time, and only once")
{
    for (const auto mode : everyMode) {
        CAPTURE(static_cast<int>(mode));
        Page rig(mode);
        rig.press(10'000);
        letTimeGoBy(ReverseButton::millisecondsToHold + 50);
        CHECK(rig.now() == afterHold(mode));
        letTimeGoBy(3 * ReverseButton::millisecondsToHold);
        CHECK(rig.now() == afterHold(mode));
        rig.letGo();
        CHECK(rig.now() == afterHold(mode));
        rig.tap(3 * ReverseButton::millisecondsToHold);
        CHECK(rig.now() == Reverse::off);
    }
}

TEST_CASE("clicks that follow each other count from the right state")
{
    for (const auto mode : everyMode) {
        CAPTURE(static_cast<int>(mode));
        Page rig(mode);
        rig.tap();
        CHECK(rig.now() == afterTap(mode));
        rig.tap(rig.quickly);
        CHECK(rig.now() == afterHold(mode));
        rig.tap(rig.quickly);
        CHECK(rig.now() == Reverse::off);
        rig.tap(rig.quickly);
        CHECK(rig.now() == afterHold(afterHold(mode)));
    }
}

TEST_CASE("the state before the first click counts")
{
    for (const auto mode : everyMode) {
        CAPTURE(static_cast<int>(mode));
        Page rig(mode);
        rig.tap();
        rig.press(rig.quickly);
        CHECK(rig.now() == afterTap(mode));
        letTimeGoBy(ReverseButton::millisecondsToHold + 50);
        CHECK(rig.now() == afterHold(mode));
        rig.letGo();
        CHECK(rig.now() == afterHold(mode));
    }
}

TEST_CASE("a finger that slides off Reverse does nothing")
{
    Page rig;
    const juce::Point<int> outside{0, -200};
    rig.press(10'000);
    letTimeGoBy(ReverseButton::millisecondsToHold / 2);
    rig.window.press(rig.button, rig.time + 500, outside);
    letTimeGoBy(2 * ReverseButton::millisecondsToHold);
    CHECK(rig.now() == Reverse::off);
    rig.window.press(rig.button, rig.time + 2500);
    letTimeGoBy(ReverseButton::millisecondsToHold / 2);
    CHECK(rig.now() == Reverse::off);
    letTimeGoBy(ReverseButton::millisecondsToHold);
    CHECK(rig.now() == Reverse::sound);
    rig.window.press(rig.button, rig.time + 4000, outside);
    rig.window.press(rig.button, rig.time + 4100);
    letTimeGoBy(2 * ReverseButton::millisecondsToHold);
    CHECK(rig.now() == Reverse::sound);
    rig.window.release(rig.button, rig.time + 7000);
    deliverMessages();
    CHECK(rig.now() == Reverse::sound);

    rig.press(10'000);
    rig.window.press(rig.button, rig.time + 50, outside);
    rig.window.release(rig.button, rig.time + 100, outside);
    deliverMessages();
    CHECK(rig.now() == Reverse::sound);
    rig.tap(rig.quickly); // Nothing came before it that could make it a double tap.
    CHECK(rig.now() == Reverse::off);
}

TEST_CASE("Return on Reverse does what a click does")
{
    Page rig;
    rig.pressWithReturn("Reverse");
    CHECK(rig.now() == Reverse::notes);
    rig.type(juce::KeyPress::returnKey);
    CHECK(rig.now() == Reverse::sound);
    letTimeGoBy(rig.quickly + 1);
    rig.type(juce::KeyPress::returnKey);
    CHECK(rig.now() == Reverse::off);
}

TEST_CASE("Reverse shows its state, and its words stay the same")
{
    Page rig;
    auto& halfSpeed = find<ToolButton>(rig.page, "Half speed");
    const auto words = rig.button.getTooltip();
    const auto isLitIn = [&rig](juce::Colour colour) {
        return pointsIn(rig.button, colour) > rig.button.getWidth() * rig.button.getHeight() / 2;
    };
    CHECK(isLitIn(look::colour::control));
    rig.workspace.setHalfSpeed(true);
    rig.workspace.setReverse(Reverse::notes);
    CHECK(isLitIn(look::colour::active));
    const int inkOfGreen = pointsIn(rig.button, look::colour::textOnActive);
    CHECK(edgeOf(rig.button) == edgeOf(halfSpeed));

    rig.workspace.setReverse(Reverse::sound);
    CHECK(isLitIn(look::colour::ribbitRed));
    CHECK(pointsIn(rig.button, look::colour::textOnActive) == inkOfGreen);
    CHECK(edgeOf(rig.button) == edgeOf(halfSpeed));
    CHECK(rig.button.getToggleState());
    CHECK(rig.button.getTooltip() == words);
    CHECK(rig.button.getButtonText() == "Reverse");
    CHECK(rig.button.getTitle() == "Reverse");

    rig.workspace.setReverse(Reverse::off);
    CHECK(isLitIn(look::colour::control));
}

TEST_CASE("when the engine has no room for the kept sound, everything stays as it was and the app says so")
{
    Page rig;
    rig.fillQueue();
    rig.press(10'000);
    letTimeGoBy(ReverseButton::millisecondsToHold + 50);
    CHECK(rig.now() == Reverse::off);
    CHECK(rig.button.getToggleState() == false);
    CHECK(find<juce::Component>(rig.page, "Message").isVisible());
    rig.run(1);
    rig.letGo();
    CHECK(rig.now() == Reverse::off);
}

TEST_CASE("the kept sound changes nothing in the song, stays on for the next one, and is off at the next start")
{
    Page rig;
    const auto before = rig.app.editor.snapshot();
    const bool couldUndo = rig.app.editor.canUndo();
    rig.workspace.setReverse(Reverse::sound);
    CHECK(rig.app.editor.snapshot() == before);
    CHECK(rig.app.editor.canUndo() == couldUndo);
    REQUIRE(rig.workspace.openSong(makeNewSong()).ok());
    deliverMessages();
    CHECK(rig.now() == Reverse::sound);

    Rig next{std::make_unique<juce::PropertySet>(rig.app.settings)};
    CHECK(next.app.workspace.reverse() == Reverse::off);
}

TEST_CASE("the kept sound comes while the song plays, and afterwards the song goes on from there")
{
    Page rig;
    rig.app.engine.keepSound();
    rig.app.engine.prepare(Rig::sampleRate, 480);
    const SoundAheadThread ahead{rig.app.engine};
    rig.workspace.tapSlot({Page::start.track, 0});
    rig.workspace.togglePlay();
    rig.run(Rig::framesPerStep * 15 / 2);
    CHECK(rig.app.engine.playhead().position.step == 7);
    rig.press(10'000);
    letTimeGoBy(ReverseButton::millisecondsToHold + 50);
    rig.letGo();
    REQUIRE(rig.now() == Reverse::sound);
    float loudest = 0;
    for (int step = 0; step < 4; ++step) // The note on step 5 sounds until the song turns round.
        loudest = std::max(loudest, rig.run(Rig::framesPerStep));
    CHECK(loudest > 0.01f);
    CHECK(rig.app.engine.playhead().position.step == 3);
    rig.tap();
    rig.runSteps(3);
    CHECK(rig.app.engine.playhead().position.step == 5);
    CHECK(rig.workspace.isPlaying());

    rig.workspace.setReverse(Reverse::sound);
    rig.runSteps(2);
    rig.clickButton("Back to start");
    rig.runSteps(1);
    CHECK(rig.app.engine.playhead().position.step == stepCount - 1);
}
