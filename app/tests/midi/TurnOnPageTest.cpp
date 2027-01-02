// Width turns with the mouse in the open synth panel while a hand plays with Write and Auto step on: on the keys of the
// screen, on the computer's keyboard and on a MIDI keyboard.

#include "../files/ExportRig.h"
#include "PlayedPage.h"
#include "synth/ControlTile.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct TurningPage : PlayedPage {
    explicit TurningPage(Keys keysToPlay) : PlayedPage(keysToPlay) { open("Edit"); }

    /// Two steps down, by the mouse.
    void turnWidth()
    {
        auto& width = find<ControlTile>(page, "Sound Width");
        const auto before = widthInSong();
        time += 5000;
        window.press(width, time);
        window.press(width, time + 20, {-10, 0});
        window.release(width, time + 40, {-10, 0});
        settle();
        REQUIRE(widthInSong() == before - 2);
    }
    double widthInSong() const
    {
        const auto& controls = app.editor.song().instruments.front().controls;
        const auto found = controls.find("width");
        return found == controls.end() ? 50 : std::get<double>(found->second);
    }
};

void forAllKeys(const std::function<void(TurningPage&)>& check)
{
    for (const auto keys : {Keys::onScreen, Keys::ofComputer, Keys::midi})
        for (const auto isPlaying : {false, true}) {
            CAPTURE(static_cast<int>(keys));
            CAPTURE(isPlaying);
            TurningPage rig{keys};
            if (isPlaying)
                rig.app.workspace.togglePlay();
            REQUIRE(rig.app.workspace.isPlaying() == isPlaying);
            const auto before = rig.app.editor.song();
            check(rig);
            CHECK(rig.app.editor.song() == before); // After Undo.
        }
}

} // namespace

TEST_CASE("a key joins a held chord after a turn of Width, on the screen, on the computer's keyboard and by MIDI")
{
    forAllKeys([](TurningPage& rig) {
        rig.down(c);
        rig.after(10);
        rig.down(e);
        rig.after(300);
        rig.turnWidth();
        rig.after(300);
        rig.down(g);
        rig.after(200);
        rig.up(c);
        rig.turnWidth();
        rig.up(e);
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
        rig.up(g);
        CHECK(rig.notesOn(0) == std::vector{c, e, g});
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
        CHECK(rig.undoAll() == 4);
    });
}

TEST_CASE("a key joins a held chord after Undo and Redo of a turn of Width, on all three kinds of keys")
{
    forAllKeys([](TurningPage& rig) {
        rig.down(c);
        rig.after(10);
        rig.down(e);
        rig.after(300);
        rig.turnWidth();
        rig.turnWidth();
        rig.after(300);
        rig.undo();
        rig.undo();
        REQUIRE(rig.widthInSong() == 50);
        rig.redo();
        REQUIRE(rig.widthInSong() == 48);
        CHECK(rig.notesOn(0) == std::vector{c, e});
        rig.after(300);
        rig.down(g);
        rig.after(200);
        for (const auto pitch : {c, e, g}) {
            CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
            rig.up(pitch);
            CHECK(rig.notesOn(0) == std::vector{c, e, g});
        }
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
        CHECK(rig.undoAll() == 3);
    });
}

TEST_CASE("a key on the screen joins a MIDI chord with the velocity of the slider, also after Undo and Redo of a turn")
{
    for (const std::string_view actions : {"", "u", "ur", "uru"}) { // u is Undo, r is Redo.
        CAPTURE(actions);
        TurningPage rig{Keys::midi};
        rig.app.workspace.setVelocity(Velocity{96});
        rig.down(c, 40);
        rig.after(300);
        rig.turnWidth();
        for (const char action : actions)
            action == 'u' ? rig.undo() : rig.redo();
        rig.after(300);
        auto& piano = *partOf<Piano>(rig.page);
        piano.touch(e, Pitch{e});
        rig.after(300);
        piano.lift(e);
        rig.up(c);
        CHECK(rig.notesOn(0) == std::vector{c, e});
        CHECK(rig.velocitiesOn(0) == std::vector{40, 96});
    }
}

TEST_CASE("a melody without gaps keeps each note on its own step while Width turns, on all three kinds of keys")
{
    forAllKeys([](TurningPage& rig) {
        const std::vector melody{c, e, d, g};
        for (std::size_t note = 0; note < melody.size(); ++note) {
            rig.down(melody[note]);
            rig.after(50);
            if (note > 0)
                rig.up(melody[note - 1]);
            rig.after(200);
            rig.turnWidth();
            rig.after(200);
        }
        rig.up(melody.back());
        for (std::size_t note = 0; note < melody.size(); ++note)
            CHECK(rig.notesOn(static_cast<int>(note)) == std::vector{melody[note]});
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 4});
        CHECK(rig.undoAll() == 8);
    });
}

TEST_CASE("Clone and Select end a held chord, also after a turn of Width, and the next key begins a chord of its own")
{
    for (const char* title : {"Clone notes", "Select between two slots"})
        for (const bool isTurned : {false, true}) {
            CAPTURE(title);
            CAPTURE(isTurned);
            forAllKeys([&](TurningPage& rig) {
                auto& workspace = rig.app.workspace;
                rig.down(c);
                rig.after(10);
                rig.down(e);
                rig.after(300);
                if (isTurned)
                    rig.turnWidth();
                rig.click(rig.placeOf(rig.button("Piano"))); // The panel covers the buttons.
                REQUIRE(workspace.hasOpenChord());
                rig.click(rig.placeOf(find(rig.page, title)));
                REQUIRE(workspace.isHalfDone());
                CHECK_FALSE(workspace.hasOpenChord());
                rig.after(300);
                rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
                CHECK_FALSE(workspace.isHalfDone());
                CHECK(workspace.cursor() == SlotPosition{0, 0});

                rig.down(g);
                rig.after(200);
                CHECK(rig.notesOn(0) == std::vector{g, e}); // On the slot of the cursor, where C was.
                workspace.undo();
                CHECK(rig.notesOn(0) == std::vector{c, e});
                for (const int key : {c, e, g})
                    rig.up(key);
                CHECK(workspace.cursor() == SlotPosition{0, 0});
                CHECK(rig.undoAll() == (isTurned ? 2 : 1));
            });
        }
}

TEST_CASE("while Clone or Select waits over a held chord, Undo and Redo do nothing by key or button, and no key hangs")
{
    enum class Before { chord, turn, undoneTurn };
    const auto check = [](TurningPage& rig, const char* title, Before before, bool isReleasedFirst) {
        auto& workspace = rig.app.workspace;
        std::vector keys{c, e};
        rig.down(c);
        rig.after(10);
        rig.down(e);
        rig.after(300);
        if (before != Before::chord)
            rig.turnWidth();
        if (before == Before::undoneTurn)
            rig.undo();
        rig.click(rig.placeOf(rig.button("Piano"))); // The panel covers the buttons.
        if (before != Before::undoneTurn) { // A new note would leave nothing to redo.
            keys.push_back(g);
            rig.down(g);
            REQUIRE(workspace.hasWaitingKeys());
        }
        REQUIRE(workspace.hasOpenChord());

        rig.click(rig.placeOf(find(rig.page, title)));
        REQUIRE(workspace.isHalfDone());
        CHECK(rig.notesOn(0) == keys);
        const auto song = rig.app.editor.snapshot();
        const auto nothingChanged = [&] {
            CHECK(rig.app.editor.snapshot() == song);
            CHECK(workspace.isHalfDone());
        };
        const auto tryAll = [&] { // Looks after each one, because Redo would hide what Undo did.
            for (const char* name : {"Undo", "Redo"}) {
                CHECK_FALSE(rig.button(name).isEnabled());
                rig.click(rig.placeOf(rig.button(name)));
                nothingChanged();
            }
            for (const int letter : {'z', 'y'}) {
                rig.type(juce::KeyPress{letter, command, 0});
                nothingChanged();
            }
        };
        tryAll();
        CHECK(rig.isAnyKeyDown());
        if (isReleasedFirst) {
            rig.letGoOfAll(keys);
            CHECK_FALSE(rig.isAnyKeyDown());
            tryAll();
        }
        rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
        CHECK_FALSE(workspace.isHalfDone());
        if (!isReleasedFirst)
            rig.letGoOfAll(keys);
        CHECK_FALSE(rig.isAnyKeyDown());
        CHECK(rig.app.editor.snapshot() == song);
        CHECK(workspace.cursor() == SlotPosition{0, 0});

        REQUIRE(rig.app.editor.canRedo() == (before == Before::undoneTurn));
        if (before == Before::undoneTurn) {
            rig.redo();
            CHECK(rig.widthInSong() == 48);
        }
        rig.after(300);
        rig.down(d);
        CHECK(rig.notesOn(0).front() == d); // The keys write again.
        rig.up(d);
        CHECK_FALSE(rig.isAnyKeyDown());
        CHECK(rig.undoAll() == (before == Before::chord ? 2 : before == Before::turn ? 4 : 3));
    };
    for (const char* title : {"Clone notes", "Select between two slots"})
        for (const auto before : {Before::chord, Before::turn, Before::undoneTurn})
            for (const bool isReleasedFirst : {false, true}) {
                CAPTURE(title);
                CAPTURE(static_cast<int>(before));
                CAPTURE(isReleasedFirst);
                forAllKeys([&](TurningPage& rig) { check(rig, title, before, isReleasedFirst); });
            }
}

namespace {
struct KnobPage : QuickPage {
    explicit KnobPage(const juce::PropertySet& settings = {}) : QuickPage({}, {}, settings)
    {
        midi.plugIn("Keyboard A");
        midi.plugIn("Keyboard B");
        model.openMidi(midi.inputs());
    }

    void choosePan()
    {
        click(placeOf(button("Edit")));
        click(placeOf(button("Knobs")));
        click(placeOf(find<ControlTile>(page, "Output Pan")));
    }

    void send(int value, int channel = 11, const juce::String& source = "Keyboard A")
    {
        midi.send(source, juce::MidiMessage::controllerEvent(channel, 0, value));
    }

    double pan() const
    {
        const auto& controls = app.editor.song().instruments.front().controls;
        const auto found = controls.find("pan");
        return found == controls.end() ? 0 : std::get<double>(found->second);
    }

    PretendKeyboards midi;
};
} // namespace

TEST_CASE("MIDI knob waits for Pan, follows only its keyboard and channel and survives restart")
{
    SettingsFile settings;
    {
        KnobPage rig;
        rig.choosePan();
        for (int value : {0, 2, 25})
            rig.send(value);
        rig.click(rig.placeOf(rig.button("Done")));
        const auto tooltip = find<ControlTile>(rig.page, "Output Pan").getTooltip();
        CHECK(tooltip.contains("Knob 0 on Keyboard A"));
        CHECK(tooltip.contains("channel 11"));
        rig.send(50);
        CHECK(rig.pan() == 0);
        rig.send(64);
        rig.send(75);
        letTimeGoBy(100);
        CHECK(rig.pan() == doctest::Approx(valueAt(controlInfo(Control::pan), 75.0 / 127)));
        rig.type(juce::KeyPress{'z', command, 0});
        CHECK(rig.pan() == 0);
        rig.send(76);
        CHECK(rig.pan() == 0);
        settings.open()->getAllProperties() = rig.app.settings.getAllProperties();
    }
    KnobPage again(*settings.open());
    for (int value : {0, 64, 127}) {
        again.send(value, 12);
        again.send(value, 11, "Keyboard B");
    }
    again.send(127);
    CHECK(again.pan() == 0);
    again.send(64);
    again.send(0);
    letTimeGoBy(200);
    CHECK(again.pan() == -100);
    again.choosePan();
    again.click(again.placeOf(again.button("Take off")));
    again.click(again.placeOf(again.button("Done")));
    again.send(0);
    again.send(127);
    CHECK(again.pan() == -100);
}

TEST_CASE("MIDI knob crosses Pan in coarse steps without jumping and a burst can reverse before repaint")
{
    KnobPage rig;
    rig.choosePan();
    for (int value : {16, 32, 48})
        rig.send(value);
    rig.click(rig.placeOf(rig.button("Done")));
    rig.send(50);
    rig.send(75);
    const double right = valueAt(controlInfo(Control::pan), 75.0 / 127);
    CHECK(rig.pan() < right);
    letTimeGoBy(100);
    CHECK(rig.pan() == doctest::Approx(right));
    for (int value : {127, 100, 75, 50, 25})
        rig.midi.sendOnly("Keyboard A", juce::MidiMessage(0xba, 0, value));
    deliverMessages();
    CHECK(rig.pan() > -50);
    letTimeGoBy(200);
    CHECK(rig.pan() == doctest::Approx(valueAt(controlInfo(Control::pan), 25.0 / 127)));
    letTimeGoBy(600);
    rig.send(127);
    letTimeGoBy(200);
    CHECK(rig.pan() == doctest::Approx(valueAt(controlInfo(Control::pan), 25.0 / 127)));
}

TEST_CASE("MIDI knob learning ignores repeats and alternating switch values")
{
    KnobPage rig;
    rig.choosePan();
    for (int value : {1, 1, 1, 127, 1, 127})
        rig.send(value);
    for (int value : {16, 32, 48})
        rig.midi.send("Keyboard A", juce::MidiMessage::controllerEvent(11, 4, value));
    rig.click(rig.placeOf(rig.button("Done")));
    for (int value : {0, 64, 65, 66})
        rig.midi.send("Keyboard A", juce::MidiMessage::controllerEvent(11, 4, value));
    CHECK(rig.pan() == doctest::Approx(valueAt(controlInfo(Control::pan), 66.0 / 127)));
}

TEST_CASE("MIDI knob lets Undo interrupt a long move and waits again after reconnecting")
{
    KnobPage rig;
    rig.choosePan();
    for (int value : {0, 25, 50})
        rig.send(value);
    rig.click(rig.placeOf(rig.button("Done")));
    rig.send(0);
    rig.send(127);
    REQUIRE(rig.pan() > 0);
    rig.type(juce::KeyPress{'z', command, 0});
    letTimeGoBy(200);
    CHECK(rig.pan() == 0);
    rig.midi.unplugAndPlugIn("Keyboard A");
    rig.send(0);
    letTimeGoBy(200);
    CHECK(rig.pan() == 0);
    rig.send(64);
    rig.send(65);
    CHECK(rig.pan() == doctest::Approx(valueAt(controlInfo(Control::pan), 65.0 / 127)));
}

TEST_CASE("MIDI knob moves Width through its stops when the keyboard skips positions")
{
    KnobPage rig;
    rig.click(rig.placeOf(rig.button("Edit")));
    rig.click(rig.placeOf(rig.button("Knobs")));
    rig.click(rig.placeOf(find<ControlTile>(rig.page, "Sound Width")));
    for (int value : {0, 25, 50})
        rig.send(value);
    rig.click(rig.placeOf(rig.button("Done")));
    rig.send(127);
    rig.send(25);
    const auto width = [&] {
        return std::get<double>(rig.app.editor.song().instruments.front().controls.at("width"));
    };
    const auto wanted = valueAt(controlInfo(Control::width), 25.0 / 127);
    CHECK(width() > wanted);
    letTimeGoBy(250);
    CHECK(width() == wanted);
}

TEST_CASE("Pan identifies both learned keyboards and Take off removes one at a time")
{
    KnobPage rig;
    rig.choosePan();
    auto& pan = find<ControlTile>(rig.page, "Output Pan");
    for (int value : {0, 2, 25})
        rig.send(value);
    rig.click(rig.placeOf(pan));
    for (int value : {0, 2, 25})
        rig.send(value, 12, "Keyboard B");
    CHECK(pan.getTooltip().contains("Keyboard A"));
    CHECK(pan.getTooltip().contains("Keyboard B"));
    rig.click(rig.placeOf(pan));
    rig.click(rig.placeOf(rig.button("Take off")));
    CHECK_FALSE(pan.getTooltip().contains("Keyboard A"));
    CHECK(pan.getTooltip().contains("Keyboard B"));
    rig.click(rig.placeOf(pan));
    rig.click(rig.placeOf(rig.button("Take off")));
    rig.click(rig.placeOf(rig.button("Done")));
    for (int value : {64, 127}) {
        rig.send(value);
        rig.send(value, 12, "Keyboard B");
    }
    letTimeGoBy(100);
    CHECK(rig.pan() == 0);
}
