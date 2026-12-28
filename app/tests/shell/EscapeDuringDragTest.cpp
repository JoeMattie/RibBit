// Escape while the mouse holds a slider, a fader or a control of the synth, on the whole page. Presses, movements and
// keys go the whole way through JUCE.

#include "../DoubleClickTime.h"
#include "PageWithButtons.h"
#include "synth/ControlTile.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct Control {
    const char* title;
    const char* panel; // The button that opens it, or nothing.
};

// Volume is not here, because it is not in the song.
constexpr std::array controls{
    Control{"Tempo", ""},
    Control{"Shuffle %", ""},
    Control{"Velocity", ""},
    Control{"Track 3 volume", "Mixer"},
    Control{"Master volume", "Mixer"},
    Control{"Track 3 send to FX 1", "Mixer"},
    Control{"FX 1 Delay Repeats", "Mixer"},
    Control{"Sound Tune", "Edit"},
    Control{"Envelope Attack", "Edit"},
    Control{"Filter Type", "Edit"},
};

struct DragPage : PageWithButtons {
    explicit DragPage(const char* panel = "") : hasPanel(*panel != 0)
    {
        REQUIRE(app.editor.apply(setMasterVolume(Volume{50})).ok()); // So that there is room above.
        for (auto* button : all<juce::Button>())
            if (hasPanel && (button->getTitle() == panel || button->getButtonText() == panel))
                clickAt(*button, button->getLocalBounds().toFloat().getCentre());
        deliverChanges();
        song = now();
        REQUIRE(isPanelOpen() == hasPanel);
    }

    void press(const juce::String& title, int later = 5000)
    {
        held = &find<juce::Component>(page, title);
        window.press(*held, time += later);
        deliverMessages();
    }
    /// To the right and up, or the other way. Counted from the press.
    void moveTo(int distance)
    {
        at = {distance, -distance};
        window.dragTo(*held, held->getLocalBounds().toFloat().getCentre() + at.toFloat(), time += 20);
        deliverMessages();
    }
    void drag(const juce::String& title)
    {
        press(title);
        for (const int distance : {10, 20, 30})
            moveTo(distance);
    }
    void release()
    {
        window.release(*held, time += 20, std::exchange(at, {}));
        held = nullptr;
        deliverMessages();
    }
    void escape() { type(juce::KeyPress::escapeKey); }

    const Song& now() const { return app.editor.song(); }
    Velocity velocityAt(SlotPosition slot) const { return noteAt(slot.track, slot.step)->velocity; }

    const bool hasPanel;
    juce::Component* held = nullptr;
    juce::Point<int> at;
};

void changeTempoTo(DragPage& rig, int tempo)
{
    REQUIRE(rig.workspace.change(setTempo(Tempo{tempo})));
    rig.deliverChanges();
}

} // namespace

TEST_CASE("Escape takes back the drag of every slider, fader and synth control, and does nothing else")
{
    for (const auto& [title, panel] : controls) {
        CAPTURE(juce::String{title});
        CAPTURE(juce::String{panel});
        DragPage rig{panel};
        changeTempoTo(rig, 99);
        rig.workspace.undo(); // So that there is something to redo.
        rig.deliverChanges();
        const auto before = rig.now();
        const auto undoStep = rig.app.editor.undoStepNumber();
        const auto checkThatNothingChanged = [&] {
            CHECK(rig.now() == before);
            CHECK(rig.app.editor.undoStepNumber() == undoStep);
            CHECK(rig.app.editor.canRedo());
            CHECK(rig.isPanelOpen() == rig.hasPanel);
        };

        rig.drag(title);
        REQUIRE(rig.now() != before);
        rig.escape();
        checkThatNothingChanged();
        rig.moveTo(-20);
        checkThatNothingChanged();
        rig.release();
        checkThatNothingChanged();

        rig.drag(title);
        rig.release();
        const auto after = rig.now();
        CHECK(after != before);
        rig.workspace.undo();
        CHECK(rig.now() == before);
        CHECK(rig.app.editor.undoStepNumber() == undoStep);
    }
}

TEST_CASE("Escape takes out of an armed automation note what the drag has put there")
{
    for (const auto& [title, panel] : controls) {
        const juce::String name{title};
        if (name == "Tempo" || name == "Shuffle %" || name == "Velocity" || name.contains("FX 1"))
            continue; // An automation note has none of them.
        CAPTURE(name);
        CAPTURE(juce::String{panel});
        DragPage rig{panel};
        rig.workspace.showSide(PatternSide::automation);
        rig.workspace.putAutomationNote({2, 2});
        rig.workspace.setArmed(true);
        rig.deliverChanges();
        const auto before = rig.now();
        rig.drag(name);
        CHECK(rig.workspace.shownAutomation().at({2, 2}).changes.size() == 1);
        rig.escape();
        rig.release();
        CHECK(rig.now() == before);
        CHECK(rig.workspace.isArmed());

        rig.drag(name);
        rig.release();
        const auto kept = rig.now();
        rig.drag(name);
        rig.moveTo(-20);
        REQUIRE(rig.now() != kept);
        rig.escape();
        rig.release();
        CHECK(rig.now() == kept); // The note goes back to what it had, and does not lose it.
    }
}

TEST_CASE("after Escape, the slider and its number show the value from before the drag")
{
    DragPage rig;
    changeTempoTo(rig, 99);
    rig.drag("Tempo");
    auto& number = find<juce::Label>(rig.page, "Tempo number");
    REQUIRE(number.getText() != "99");
    rig.escape();
    CHECK(number.getText() == "99");
    CHECK(find<juce::Slider>(rig.page, "Tempo").getValue() == 99);
    rig.release();
    CHECK(number.getText() == "99");
}

TEST_CASE("Escape ends no Clone and closes no panel during a drag, however long the key is held")
{
    static bool isDown = false;
    const juce::ScopedValueSetter key{EscapeWhileHeld::isEscapeDown, +[] { return isDown; }};
    // Clone is off while the mixer covers the notes, and the Synth panel covers Tempo.
    for (const auto& [title, panel] : {std::pair{"Volume", "Edit"}, {"Tempo", "Mixer"}, {"Master volume", "Mixer"}}) {
        CAPTURE(juce::String{title});
        DragPage rig{panel};
        const bool isCloning = juce::String{panel} == "Edit";
        if (isCloning)
            rig.workspace.pressClone();
        const auto before = rig.now();
        const auto volume = rig.app.listeningVolume.now();
        const auto checkThatAllIsOpen = [&] {
            CHECK(rig.now() == before);
            CHECK(rig.app.listeningVolume.now() == volume);
            CHECK(rig.workspace.isCloning() == isCloning);
            CHECK(rig.isPanelOpen());
        };

        rig.drag(title);
        isDown = true;
        rig.escape();
        rig.escape(); // The key repeats.
        checkThatAllIsOpen();
        rig.release();
        rig.escape();
        checkThatAllIsOpen();

        isDown = false;
        rig.window.getPeer()->handleKeyUpOrDown(false);
        if (isCloning) {
            rig.escape();
            CHECK_FALSE(rig.workspace.isCloning());
            CHECK(rig.isPanelOpen());
        }
        rig.escape();
        CHECK_FALSE(rig.isPanelOpen());
    }
}

TEST_CASE("Escape gives every selected note the velocity it had before the drag")
{
    DragPage rig;
    const SlotPosition other{4, 9};
    rig.put(rig.start.track, rig.start.step, Note{.pitch = Pitch{60}, .velocity = Velocity{40}});
    rig.put(other.track, other.step, Note{.pitch = Pitch{67}, .velocity = Velocity{90}});
    rig.workspace.tapSlot(rig.start); // Velocity shows this note from now on.
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    rig.workspace.selectAll();
    const auto shown = rig.workspace.velocity();
    const auto before = rig.now();

    rig.drag("Velocity");
    REQUIRE(rig.velocityAt(rig.start) == rig.velocityAt(other));
    REQUIRE(rig.now() != before);
    rig.escape();
    CHECK(rig.now() == before);
    CHECK(rig.workspace.velocity() == shown);
    rig.release();
    CHECK(rig.now() == before);
}

TEST_CASE("Escape also takes back the velocity for the next note, where there is no note yet")
{
    DragPage rig;
    rig.workspace.tapSlot({3, 3});
    const auto before = rig.workspace.velocity();
    rig.drag("Velocity");
    REQUIRE(rig.workspace.velocity() != before);
    rig.escape();
    CHECK(rig.workspace.velocity() == before);
    rig.release();
    CHECK(rig.workspace.velocity() == before);
    CHECK(rig.now() == rig.song);
}

TEST_CASE("Escape during the second press of a double click leaves the value from before that press")
{
    const DoubleClickTime doubleClickTime{500};
    for (const auto& [title, panel] : controls) {
        CAPTURE(juce::String{title});
        CAPTURE(juce::String{panel});
        DragPage rig{panel};
        rig.drag(title); // Else it can be at its usual value.
        rig.release();
        rig.press(title);
        rig.release();
        const auto before = rig.now();
        rig.press(title, 60);
        rig.escape();
        rig.release();
        rig.waitForTimers(300); // A tap on a synth control waits this long.
        rig.deliverChanges();
        CHECK(rig.now() == before);
        if (const auto* tile = dynamic_cast<ControlTile*>(&find<juce::Component>(rig.page, title)))
            CHECK_FALSE(tile->isTyping());
        CHECK(rig.isPanelOpen() == rig.hasPanel);
    }
}

TEST_CASE("what Undo or another song has brought during a drag stays after Escape")
{
    for (const auto& [title, panel] : controls)
        for (const bool isUndo : {true, false}) {
            CAPTURE(juce::String{title});
            CAPTURE(juce::String{panel});
            CAPTURE(isUndo);
            DragPage rig{panel};
            rig.drag(title);
            Song other = makeNewSong();
            other.tempo = Tempo{77};
            other.masterVolume = Volume{33};
            if (isUndo)
                rig.workspace.undo();
            else
                REQUIRE(rig.workspace.openSong(other).ok());
            rig.deliverChanges();
            deliverMessages();
            const auto before = rig.now();
            rig.escape();
            CHECK(rig.now() == before);
            rig.release();
            CHECK(rig.now() == before);
            CHECK(rig.isPanelOpen() == rig.hasPanel);
        }
}

TEST_CASE("a note that a key writes during a drag stays, and the value goes back all the same")
{
    DragPage rig;
    rig.workspace.tapSlot({3, 3});
    rig.workspace.setWriting(true);
    const auto tempo = rig.now().tempo;
    rig.drag("Tempo");
    rig.workspace.letGo(rig.workspace.pressKey(Pitch{64}));
    REQUIRE(rig.noteAt(3, 3) != nullptr);
    rig.escape();
    CHECK(rig.now().tempo == tempo);
    CHECK(rig.noteAt(3, 3) != nullptr);
    rig.release();
    CHECK(rig.now().tempo == tempo);
}

TEST_CASE("while the mouse holds a slider, a fader or a synth control, a finger or a pen does nothing to it")
{
    using Source = juce::MouseInputSource::InputSourceType;
    std::vector others{Source::pen};
#if !JUCE_MAC
    others.push_back(Source::touch); // A Mac has no touch mouse source.
#endif
    for (const auto other : others)
        for (const auto& [title, panel] : controls) {
            CAPTURE(static_cast<int>(other));
            CAPTURE(juce::String{title});
            CAPTURE(juce::String{panel});
            DragPage rig{panel};
            rig.drag(title);
            rig.moveTo(40);
            rig.release();
            const auto alone = rig.now();
            rig.workspace.undo();
            rig.deliverChanges();
            REQUIRE(rig.now() != alone);

            auto& control = find<juce::Component>(rig.page, title);
            rig.window.release(control, rig.time += 1000, {}, other); // JUCE drops the first event of a pen.
            rig.drag(title);
            const auto before = rig.now();
            const auto middle = control.getLocalBounds().toFloat().getCentre();
            const auto beside = middle.translated(-std::min(15.0f, middle.x / 2), 5);
            const auto* touched = rig.page.getComponentAt(rig.page.getLocalPoint(&control, beside));
            REQUIRE((touched == &control || control.isParentOf(touched))); // And not what is next to it.
            for (int tap = 0; tap < 2; ++tap) {
                rig.window.pressAt(control, beside, rig.time += 20, other);
                rig.window.releaseAt(control, beside, rig.time += 20, other);
            }
            rig.window.pressAt(control, beside, rig.time += 20, other);
            rig.window.dragTo(control, middle.translated(-40, 30), rig.time += 20, other);
            deliverMessages();
            CHECK(rig.now() == before);

            rig.moveTo(40);
            rig.release();
            CHECK(rig.now() == alone);
            rig.window.dragTo(control, middle.translated(-60, 50), rig.time += 20, other); // It is still down.
            rig.window.releaseAt(control, middle.translated(-60, 50), rig.time += 20, other);
            rig.waitForTimers(300); // A tap on a synth control waits this long.
            rig.deliverChanges();
            CHECK(rig.now() == alone);

            rig.workspace.undo();
            CHECK(rig.now() == rig.song); // The drag is one step, as without the other one.
        }
}

TEST_CASE("Escape goes to whatever is there when the panel has closed during the drag")
{
    DragPage rig{"Mixer"};
    rig.drag("Track 3 volume");
    rig.touchButton("Mixer");
    REQUIRE_FALSE(rig.isPanelOpen());
    rig.touchButton(cloneTitle);
    REQUIRE(rig.workspace.isCloning());
    rig.escape();
    CHECK_FALSE(rig.workspace.isCloning());
    rig.window.releaseAt(rig.page, {1.0f, 1.0f}, rig.time += 20); // Or the next test begins with the button down.
}
