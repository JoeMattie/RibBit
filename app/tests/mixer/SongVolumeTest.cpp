// The Volume slider in the upper row of controls, which is Master of the mixer in a second place. All of this happens
// on the whole page. Clicks and the wheel go the whole way through JUCE, so it counts them as it does in the app.

#include "../DoubleClickTime.h"
#include "../HiddenWindow.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "grid/GridArea.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr int atFirst = 73; // Which no click and no notch of the wheel gives by accident.

Song songAt(int volume)
{
    Song song = songWithFourPatterns();
    song.masterVolume = Volume{volume};
    return song;
}

struct VolumePage : Rig {
    explicit VolumePage(bool withMixer = false) : isMixerOpen(withMixer)
    {
        window.setWantsKeyboardFocus(true); // As the real one does.
        open(songAt(atFirst));
        if (isMixerOpen)
            find(page, "Mixer").onClick();
        settle();
    }

    void open(const Song& song)
    {
        REQUIRE(app.workspace.openSong(song).ok());
        settle();
    }
    void settle()
    {
        deliverMessages();
        deliverChanges();
    }

    juce::Slider& slider() { return find<juce::Slider>(page, "Volume"); }
    juce::Label& number() { return find<juce::Label>(page, "Volume number"); }
    mixer::VolumeFader& master() { return find<mixer::VolumeFader>(page, "Master volume"); }
    juce::Label& masterNumber() { return find<juce::Label>(page, "Master volume number"); }

    int volume() const { return app.editor.song().masterVolume.value(); }

    // Everything on the page that shows it, and the song.
    void checkThatAllSay(int amount)
    {
        settle();
        const auto text = juce::String(amount) + "%";
        CHECK(volume() == amount);
        CHECK(juce::roundToInt(slider().getValue()) == amount);
        CHECK(number().getText() == text);
        if (!isMixerOpen)
            return;
        CHECK(master().volume().value() == amount);
        CHECK(masterNumber().getText() == text);
    }

    juce::Point<float> placeOf(double amount)
    {
        auto& of = slider();
        return {static_cast<float>(of.getPositionOfValue(amount)), static_cast<float>(of.getHeight()) / 2};
    }

    static constexpr int muchLater = 5000, soon = 150; // In milliseconds. Soon enough for a double-click.

    void press(double amount, int later = muchLater) { window.pressAt(slider(), placeOf(amount), time += later); }
    void dragTo(double amount) { window.dragTo(slider(), placeOf(amount), time += 10); }
    void release(double amount) { window.releaseAt(slider(), placeOf(amount), time += 10); }
    void click(double amount, int later = muchLater)
    {
        press(amount, later);
        release(amount);
    }
    void turnWheel(int upOrDown) // By one notch, so 1 or -1.
    {
        const auto turned = FaderMouse::oneNotch * static_cast<float>(upOrDown);
        window.turnWheelAt(slider(), placeOf(50), {0.0f, turned, false, false, false}, time += 10);
    }

    // A hand on any slider that lies down. It holds it until letGoOf().
    void hold(juce::Slider& any)
    {
        heldAt = any.getLocalBounds().toFloat().getCentre();
        window.pressAt(any, heldAt, time += muchLater);
    }
    void pull(juce::Slider& any, float distance)
    {
        heldAt.x += distance;
        window.dragTo(any, heldAt, time += 10);
        settle();
    }
    void letGoOf(juce::Slider& any)
    {
        window.releaseAt(any, heldAt, time += 10);
        settle();
    }

    void undo() { app.workspace.undo(); }
    void redo() { app.workspace.redo(); }
    const Song& song() const { return app.editor.song(); }

    juce::Point<float> heldAt;
    const bool isMixerOpen;
    const DoubleClickTime doubleClickTime{500};
    juce::int64 time = 1'000'000;
    PageView page{model};
    HiddenWindow window{page};
};
} // namespace

TEST_CASE("Volume and Master show the same, whichever of the two is moved")
{
    for (const bool isMixerOpen : {false, true}) {
        CAPTURE(isMixerOpen);
        VolumePage rig{isMixerOpen};
        rig.checkThatAllSay(73);
        rig.click(40);
        rig.checkThatAllSay(40);
        rig.number().setText("55", juce::sendNotificationSync);
        rig.checkThatAllSay(55);
        rig.turnWheel(1);
        rig.checkThatAllSay(56);
        rig.undo();
        rig.checkThatAllSay(55);
        rig.redo();
        rig.checkThatAllSay(56);
        rig.open(songAt(12));
        rig.checkThatAllSay(12);
        if (!isMixerOpen)
            continue;
        rig.masterNumber().setText("90", juce::sendNotificationSync);
        rig.checkThatAllSay(90);
        FaderMouse{rig.master()}.drag(30.0f);
        CHECK(rig.volume() < 90);
        rig.checkThatAllSay(rig.volume());
        rig.undo();
        rig.checkThatAllSay(90);
    }
}

TEST_CASE("the slider has the scale of Master, with 25% in the middle")
{
    VolumePage rig{true};
    for (int amount = 0; amount <= 100; ++amount) {
        CAPTURE(amount);
        CHECK(rig.slider().valueToProportionOfLength(amount) ==
              doctest::Approx(rig.master().valueToProportionOfLength(amount)));
    }
    const auto middle = (rig.placeOf(0) + rig.placeOf(100)) / 2.0f;
    rig.window.clickAt(rig.slider(), middle, rig.time);
    rig.checkThatAllSay(25);
}

TEST_CASE("a drag down to 0 in many small moves is one step to undo, which brings back exactly the volume from before")
{
    constexpr int moves = 60, framesPerMove = 480;
    for (const bool isMixerOpen : {false, true})
        for (const bool isPlaying : {false, true})
            for (const int grabbedAt : {atFirst, 60}) { // On its thumb, and beside it.
                CAPTURE(isMixerOpen);
                CAPTURE(isPlaying);
                CAPTURE(grabbedAt);
                VolumePage rig{isMixerOpen};
                rig.put(0, 0, noteWith(60));
                if (isPlaying) {
                    rig.app.workspace.togglePlay();
                    REQUIRE(rig.run(4000) > 0);
                }
                rig.press(grabbedAt);
                for (int move = 1; move <= moves; ++move) {
                    rig.dragTo(grabbedAt * (1.0 - static_cast<double>(move) / moves));
                    if (isPlaying)
                        rig.run(framesPerMove);
                    rig.settle();
                }
                rig.release(0);
                rig.checkThatAllSay(0);
                if (isPlaying) {
                    rig.run(2 * framesPerMove); // The volume gets there over 20 ms.
                    CHECK(rig.run(framesPerMove) == 0.0f);
                }

                rig.undo();
                rig.checkThatAllSay(atFirst);
                CHECK(rig.noteAt(0, 0));
                rig.redo();
                rig.checkThatAllSay(0);
                rig.undo();
                rig.checkThatAllSay(atFirst);
                CHECK(rig.app.workspace.isPlaying() == isPlaying);
                rig.undo();
                CHECK_FALSE(rig.noteAt(0, 0));
                CHECK_FALSE(rig.app.editor.canUndo());
            }
}

TEST_CASE("a click jumps there, and a double-click sets 100%. Each is one step to undo")
{
    for (const bool isMixerOpen : {false, true}) {
        CAPTURE(isMixerOpen);
        VolumePage rig{isMixerOpen};
        rig.click(40);
        rig.checkThatAllSay(40);
        rig.click(20);
        rig.click(20, VolumePage::soon);
        rig.checkThatAllSay(100);
        rig.click(50);
        rig.checkThatAllSay(50);

        rig.undo();
        rig.checkThatAllSay(100);
        rig.undo();
        rig.checkThatAllSay(40);
        rig.undo();
        rig.checkThatAllSay(atFirst);
        CHECK_FALSE(rig.app.editor.canUndo());
        rig.redo();
        rig.redo();
        rig.checkThatAllSay(100);
    }
}

TEST_CASE("the second click may take as long as the system allows")
{
    VolumePage rig;
    const DoubleClickTime slow{900};
    rig.click(40);
    waitInRealTime(700);
    rig.click(40, 700);
    rig.checkThatAllSay(100);
    rig.undo();
    rig.checkThatAllSay(atFirst);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a drag right after a click, and the wheel right after a drag, are steps of their own")
{
    VolumePage rig;
    rig.click(40);
    rig.press(40, VolumePage::soon);
    rig.dragTo(30);
    rig.dragTo(10);
    rig.release(10);
    rig.turnWheel(1);
    rig.checkThatAllSay(11);
    for (const int before : {10, 40, atFirst}) {
        rig.undo();
        rig.checkThatAllSay(before);
    }
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a click and the wheel within the time of a double-click may share one step, and Undo gives a volume from before")
{
    struct Case {
        int doubleClickMs;
        int wheelAfterMs;
    };
    for (const auto& test : {Case{500, 150}, Case{200, 350}})
        for (const bool isMixerOpen : {false, true}) {
            CAPTURE(isMixerOpen);
            CAPTURE(test.doubleClickMs);
            CAPTURE(test.wheelAfterMs);
            VolumePage rig{isMixerOpen};
            const DoubleClickTime timeout{test.doubleClickMs};
            rig.click(25);
            letTimeGoBy(test.wheelAfterMs);
            rig.time += test.wheelAfterMs;
            rig.turnWheel(1);
            constexpr int last = 26;
            rig.checkThatAllSay(last);

            rig.undo();
            rig.settle();
            const int afterOne = rig.volume();
            CHECK((afterOne == 25 || afterOne == atFirst));
            rig.checkThatAllSay(afterOne);

            while (rig.app.editor.canUndo())
                rig.undo();
            rig.checkThatAllSay(atFirst);
            CHECK_FALSE(rig.app.editor.canUndo());

            while (rig.app.editor.canRedo())
                rig.redo();
            rig.checkThatAllSay(last);
            CHECK_FALSE(rig.app.editor.canRedo());
        }
}

TEST_CASE("a turn of the wheel after the time of a double-click is a step of its own")
{
    struct Case {
        int doubleClickMs;
        int wheelAfterMs;
    };
    for (const auto& test : {Case{500, 750}, Case{200, 750}, Case{900, 1200}})
        for (const bool isMixerOpen : {false, true}) {
            CAPTURE(isMixerOpen);
            CAPTURE(test.doubleClickMs);
            CAPTURE(test.wheelAfterMs);
            VolumePage rig{isMixerOpen};
            const DoubleClickTime timeout{test.doubleClickMs};
            rig.click(25);
            if (test.doubleClickMs > 500 && !isMixerOpen) // Only here the double-click time itself is the limit.
                waitInRealTime(test.wheelAfterMs);
            else
                letTimeGoBy(test.wheelAfterMs);
            rig.time += test.wheelAfterMs;
            rig.turnWheel(1);
            rig.checkThatAllSay(26);

            rig.undo();
            rig.checkThatAllSay(25);
            rig.undo();
            rig.checkThatAllSay(atFirst);
            CHECK_FALSE(rig.app.editor.canUndo());
        }
}

TEST_CASE("the wheel moves Volume as far as Master, and one turn is one step to undo")
{
    VolumePage byMaster{true};
    FaderMouse overMaster{byMaster.master()};
    for (int notch = 1; notch <= 3; ++notch)
        overMaster.turnWheel(-1);
    const int turnedDown = byMaster.volume();
    overMaster.turnWheel(1);
    const int turnedUp = byMaster.volume();
    REQUIRE(turnedDown < turnedUp);
    REQUIRE(turnedUp < atFirst);

    for (const bool isMixerOpen : {false, true}) {
        CAPTURE(isMixerOpen);
        VolumePage rig{isMixerOpen};
        for (int notch = 1; notch <= 3; ++notch)
            rig.turnWheel(-1);
        rig.checkThatAllSay(turnedDown);
        waitInRealTime(700);
        rig.turnWheel(1);
        rig.checkThatAllSay(turnedUp);
        rig.undo();
        rig.checkThatAllSay(turnedDown);
        rig.undo();
        rig.checkThatAllSay(atFirst);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("a typed volume is one step to undo, and nonsense changes nothing")
{
    VolumePage rig{true};
    auto& number = rig.number();
    number.showEditor();
    auto* editor = number.getCurrentTextEditor();
    REQUIRE(editor != nullptr);
    CHECK(editor->getText() == "73"); // All of it selected, so that the next digits take its place.
    editor->insertTextAtCaret("x3.5%");
    number.hideEditor(false);
    rig.checkThatAllSay(35);
    for (const char* nonsense : {"", "loud", "-5"}) {
        CAPTURE(nonsense);
        number.setText(nonsense, juce::sendNotificationSync);
        rig.checkThatAllSay(35);
    }
    number.setText("250", juce::sendNotificationSync);
    rig.checkThatAllSay(100);
    rig.undo();
    rig.checkThatAllSay(35);
    rig.undo();
    rig.checkThatAllSay(atFirst);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("what changes the volume while a hand holds the slider stays, until the slider is pressed again")
{
    struct Change {
        const char* what;
        std::function<void(VolumePage&)> make;
        int volume;
    };
    const auto undo = [](VolumePage& rig) { rig.undo(); };
    const auto typeIntoMaster = [](VolumePage& rig) {
        rig.masterNumber().setText("90", juce::sendNotificationSync);
    };
    const auto open = [](int volume) {
        return [volume](VolumePage& rig) { REQUIRE(rig.app.workspace.openSong(songAt(volume)).ok()); };
    };
    for (const auto& change :
         {Change{"Undo", undo, atFirst}, Change{"Master", typeIntoMaster, 90}, Change{"another song", open(12), 12},
          Change{"another song with the same volume", open(40), 40}})
        for (const bool pageKnows : {false, true}) {
            CAPTURE(change.what);
            CAPTURE(pageKnows);
            VolumePage rig{true};
            rig.press(60);
            rig.dragTo(40);
            rig.checkThatAllSay(40);
            change.make(rig);
            if (pageKnows)
                rig.settle();
            rig.dragTo(30);
            rig.release(30);
            rig.checkThatAllSay(change.volume);
            rig.click(50);
            rig.checkThatAllSay(50);
        }
}

TEST_CASE("while Clone or Select waits, Volume works as Tempo does, and neither of them ends it")
{
    const auto source = SlotRect::single({2, 6});
    for (const juce::String name : {"Tempo", "Volume"})
        for (const auto press : {&Workspace::pressClone, &Workspace::pressSelect})
            for (const bool isMixerOpen : {false, true})
                for (const bool isPlaying : {false, true}) {
                    CAPTURE(name);
                    CAPTURE(isMixerOpen);
                    CAPTURE(isPlaying);
                    VolumePage rig{isMixerOpen};
                    auto& workspace = rig.app.workspace;
                    auto& slider = find<juce::Slider>(rig.page, name);
                    auto& number = find<juce::Label>(rig.page, name + " number");
                    const auto& undo = find(rig.page, "Undo");
                    rig.put(2, 6, noteWith(60));
                    workspace.select(source);
                    if (isPlaying) {
                        workspace.togglePlay();
                        rig.runSteps(1);
                    }
                    const Song before = rig.song();
                    (workspace.*press)();
                    const bool isCloning = workspace.isCloning();
                    CAPTURE(isCloning);
                    const auto checkStillWaits = [&] {
                        CHECK(workspace.isHalfDone());
                        CHECK(workspace.isCloning() == isCloning);
                        CHECK(workspace.selection() == source);
                        CHECK(workspace.isPlaying() == isPlaying);
                        CHECK_FALSE(undo.isEnabled());
                    };
                    checkStillWaits();

                    rig.hold(slider);
                    for (int move = 0; move < 5; ++move)
                        rig.pull(slider, -10.0f);
                    rig.letGoOf(slider);
                    const Song dragged = rig.song();
                    CHECK(dragged != before);
                    checkStillWaits();

                    number.setText("55", juce::sendNotificationSync);
                    rig.settle();
                    const Song typed = rig.song();
                    CHECK(typed != dragged);
                    CHECK(number.getText().startsWith("55"));
                    checkStillWaits();

                    number.showEditor();
                    REQUIRE(number.getCurrentTextEditor() != nullptr);
                    number.getCurrentTextEditor()->setText("66");
                    rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
                    rig.settle();
                    CHECK_FALSE(number.isBeingEdited());
                    CHECK(rig.song() == typed);
                    checkStillWaits(); // That Escape was for the field.

                    workspace.cancelHalfDone();
                    CHECK(undo.isEnabled());
                    rig.undo();
                    CHECK(rig.song() == dragged);
                    rig.undo();
                    CHECK(rig.song() == before);
                }
}

TEST_CASE("a second finger places the copy of Clone while a hand moves Volume or Tempo, which goes on after that")
{
    constexpr auto pen = juce::MouseInputSource::InputSourceType::pen; // JUCE knows no fingers on a Mac.
    for (const juce::String name : {"Tempo", "Volume"})
        for (const bool isPlaying : {false, true}) {
            CAPTURE(name);
            CAPTURE(isPlaying);
            VolumePage rig;
            auto& workspace = rig.app.workspace;
            auto& slider = find<juce::Slider>(rig.page, name);
            auto& grid = find<GridArea>(rig.page, "Grid");
            rig.window.clickAt(rig.page, {1.0f, 1.0f}, 1, pen); // The first event of a new source can be lost.
            rig.put(2, 6, noteWith(60));
            workspace.select(SlotRect::single({2, 6}));
            if (isPlaying) {
                workspace.togglePlay();
                rig.runSteps(1);
            }
            const Song before = rig.song();
            workspace.pressClone();
            REQUIRE(workspace.isCloning());
            rig.hold(slider);
            rig.pull(slider, -20.0f);
            const Song moved = rig.song();
            REQUIRE(moved != before);

            rig.window.clickAt(grid, grid.slotPlaces().slot({8, 17}).getCentre(), rig.time += 10, pen);
            rig.settle();
            CHECK_FALSE(workspace.isHalfDone());
            REQUIRE(rig.noteAt(8, 17));
            const Song placed = rig.song();
            rig.pull(slider, -20.0f);
            rig.letGoOf(slider);
            CHECK(rig.song() != placed);

            for (const auto& earlier : {placed, moved, before}) {
                rig.undo();
                CHECK(rig.song() == earlier);
            }
            CHECK(workspace.isPlaying() == isPlaying);
        }
}

TEST_CASE("a held chord takes a move of Volume for the same kind of change as a move of Master")
{
    struct After {
        SlotGrid slots;
        SlotPosition cursor;
        int undoSteps = 0;
    };
    const auto play = [](bool isPlaying, const std::function<void(VolumePage&)>& change) {
        VolumePage rig{true};
        auto& workspace = rig.app.workspace;
        workspace.setWriting(true);
        rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
        if (isPlaying) {
            workspace.togglePlay();
            rig.runSteps(1);
        }
        std::vector<Press> keys;
        for (const int pitch : {48, 52, 55}) {
            if (pitch == 55) {
                const int volume = rig.volume();
                change(rig);
                rig.settle();
                REQUIRE(rig.volume() != volume);
            }
            keys.push_back(workspace.pressKey(Pitch{pitch}));
            rig.clock += std::chrono::milliseconds{300};
            VolumePage::waitForTimers(10);
        }
        for (const auto key : keys)
            workspace.letGo(key);
        After after{.slots = workspace.shownSlots(), .cursor = workspace.cursor()};
        for (; rig.app.editor.canUndo(); ++after.undoSteps)
            rig.undo();
        return after;
    };
    for (const bool isPlaying : {false, true}) {
        CAPTURE(isPlaying);
        const auto check = [&](const std::function<void(VolumePage&)>& byVolume,
                               const std::function<void(VolumePage&)>& byMaster) {
            const After expected = play(isPlaying, byMaster), after = play(isPlaying, byVolume);
            CHECK(after.slots == expected.slots);
            CHECK(after.cursor == expected.cursor);
            CHECK(after.undoSteps == expected.undoSteps);
        };
        check(
            [](VolumePage& rig) {
                rig.hold(rig.slider());
                rig.pull(rig.slider(), -20.0f);
                rig.letGoOf(rig.slider());
            },
            [](VolumePage& rig) { FaderMouse{rig.master()}.drag(30.0f); });
        check([](VolumePage& rig) { rig.number().setText("41", juce::sendNotificationSync); },
              [](VolumePage& rig) { rig.masterNumber().setText("41", juce::sendNotificationSync); });
        check([](VolumePage& rig) { rig.turnWheel(-1); },
              [](VolumePage& rig) { FaderMouse{rig.master()}.turnWheel(-1); });
    }
}

TEST_CASE("a volume that was typed for one song is not used for the next one")
{
    VolumePage rig;
    rig.number().showEditor();
    REQUIRE(rig.number().getCurrentTextEditor() != nullptr);
    rig.number().getCurrentTextEditor()->setText("20");
    rig.open(songAt(60));
    CHECK_FALSE(rig.number().isBeingEdited());
    rig.checkThatAllSay(60);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("the page may go away while a hand holds Volume")
{
    auto rig = std::make_unique<VolumePage>();
    rig->press(60);
    rig->dragTo(40);
    rig.reset();
    letTimeGoBy(700); // Nothing of it may call after that.
}

TEST_CASE("a move of Volume sounds exactly like the same move of Master, also while it plays")
{
    VolumePage byVolume{true}, byMaster{true};
    for (auto* rig : {&byVolume, &byMaster}) {
        rig->put(0, 0, noteWith(60));
        rig->app.workspace.togglePlay();
        REQUIRE(rig->run(4000) > 0);
    }
    const auto record = [](VolumePage& rig) {
        std::vector<float> left(480), right(left.size());
        rig.app.engine.process(left.data(), right.data(), static_cast<int>(left.size()));
        return left;
    };
    bool wasHeard = false;
    for (const int amount : {60, 40, 20, 5, 0, 0, 0, 100, 100, 100, 50}) {
        CAPTURE(amount);
        byVolume.slider().setValue(amount, juce::sendNotificationSync);
        byMaster.master().setValue(amount, juce::sendNotificationSync);
        const auto sound = record(byVolume);
        CHECK(sound == record(byMaster));
        wasHeard = wasHeard || std::ranges::any_of(sound, [](float sample) { return std::abs(sample) > 0.001f; });
    }
    CHECK(wasHeard);
}

TEST_CASE("Volume has a name, a tooltip that says what it is, and room for 100%")
{
    VolumePage rig;
    rig.number().setText("100", juce::sendNotificationSync);
    rig.checkThatAllSay(100);
    CHECK(rig.slider().getTextFromValue(100) == "100%"); // For screen readers.
    CHECK(rig.slider().getTooltip().contains("Master"));
    CHECK(rig.number().getTooltip().contains("Click to type"));
    const auto& number = rig.number();
    const auto room = number.getBorderSize().subtractedFrom(number.getLocalBounds()).getWidth();
    CHECK(juce::GlyphArrangement::getStringWidthInt(number.getFont(), number.getText()) <= room);
}
