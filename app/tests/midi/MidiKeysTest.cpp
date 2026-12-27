#include "MidiRig.h"

#include "shell/LastInput.h"

#include <functional>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct AppInFront {
    static bool isInFront() { return true; }
    static bool isBehind() { return false; }
    AppInFront() { LastInput::isAppInFront = &isInFront; }
    ~AppInFront() { LastInput::isAppInFront = &isInFront; }
    static void set(bool inFront) { LastInput::isAppInFront = inFront ? &isInFront : &isBehind; }
};

LiveEngine::Clock::time_point at(int milliseconds)
{
    return LiveEngine::Clock::time_point{std::chrono::milliseconds{milliseconds}};
}

} // namespace

TEST_CASE("a MIDI key plays, writes and turns green as the key on the screen does, on the piano and on the Keytar")
{
    for (const bool withTwoRows : {false, true}) {
        CAPTURE(withTwoRows);
        MidiRig rig(true, withTwoRows);
        rig.cursorOn(6, 3);
        rig.hit(48, 90);
        CHECK(rig.slotsOn(3, 2) == "- C-1 - -");
        CHECK(rig.noteAt(5, 2)->velocity == Velocity(90));
        CHECK(rig.noteAt(5, 2)->instrument == InstrumentNumber(1));
        CHECK(rig.tracksHeard() == "6");
        CHECK(rig.keysDown() == "C-1");
        CHECK(rig.cursor() == "6:3");
        rig.letGoOfKey(48);
        CHECK(rig.tracksHeard() == "");
        CHECK(rig.keysDown() == "");
        CHECK(rig.cursor() == "6:4");
        CHECK(rig.undoAll() == 1);
        CHECK(rig.notesWritten() == 0);
    }
}

TEST_CASE("with Write off, a MIDI key only plays, also with Computer off")
{
    MidiRig rig;
    rig.app.workspace.setWriting(false);
    rig.app.toggles.setComputerKeysPlayNotes(false);
    rig.hit(48);
    CHECK(rig.tracksHeard() == "1");
    CHECK(rig.notesWritten() == 0);
    rig.letGoOfKey(48);
    CHECK(rig.tracksHeard() == "");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a hard hit is louder than a soft one")
{
    const auto loudnessOf = [](int velocity) {
        MidiRig rig;
        rig.hit(48, velocity);
        return rig.run(Rig::framesPerStep);
    };
    const float soft = loudnessOf(30);
    CHECK(soft > silent);
    CHECK(loudnessOf(120) > 2 * soft);
}

TEST_CASE("a MIDI key brings its own velocity while Clone or Select waits, and Velocity keeps its number")
{
    for (const auto press : {&Workspace::pressClone, &Workspace::pressSelect}) {
        CAPTURE(press == &Workspace::pressClone);
        const auto loudnessOf = [press](int velocity) {
            MidiRig rig;
            auto& workspace = rig.app.workspace;
            rig.put(0, 0, noteWith(60, 90));
            rig.cursorOn(1, 1);
            (workspace.*press)();
            REQUIRE(workspace.isHalfDone());
            const Song before = rig.app.editor.song();
            rig.hit(48, velocity);
            const float loudness = rig.run(Rig::framesPerStep);
            rig.letGoOfKey(48);
            CHECK(rig.app.editor.song() == before);
            CHECK(workspace.isHalfDone());
            CHECK(workspace.velocity() == Velocity(90));

            workspace.cancelHalfDone();
            CHECK(workspace.velocity() == Velocity(90));
            rig.cursorOn(1, 5);
            rig.hit(48, velocity);
            rig.letGoOfKey(48);
            REQUIRE(rig.noteAt(0, 4) != nullptr);
            CHECK(rig.noteAt(0, 4)->velocity == Velocity(velocity));
            return loudness;
        };
        const float soft = loudnessOf(30);
        CHECK(soft > silent);
        CHECK(loudnessOf(120) > 2 * soft);
    }
}

TEST_CASE("the note numbers of MIDI from C-0 to C-7 play, and all others do nothing")
{
    MidiRig rig;
    for (const int number : {0, 21, 35, 121, 127}) {
        CAPTURE(number);
        rig.hit(number);
        CHECK(rig.tracksHeard() == "");
        rig.letGoOfKey(number);
    }
    CHECK(rig.notesWritten() == 0);
    CHECK(rig.cursor() == "1:1");
    int step = 1;
    for (const auto& [number, name] : {std::pair{36, "C-0"}, std::pair{60, "C-2"}, std::pair{120, "C-7"}}) {
        rig.hit(number);
        rig.letGoOfKey(number);
        CHECK(rig.slotsOn(step++) == juce::String(name) + " - - -");
    }
}

TEST_CASE("a MIDI key keeps its note when the view moves, and the view stays when the key lies outside")
{
    for (const bool withTwoRows : {false, true}) {
        CAPTURE(withTwoRows);
        MidiRig rig(true, withTwoRows);
        const Pitch first = rig.keys().firstKey();
        rig.hit(96);
        CHECK(rig.tracksHeard() == "1");
        CHECK(rig.keysDown() == "");
        CHECK(rig.keys().firstKey() == first);
        rig.letGoOfKey(96);

        rig.hit(60);
        find(rig.area, "Octave up").onClick();
        CHECK(rig.keys().firstKey() == Pitch(first.value() + 12));
        CHECK(rig.tracksHeard() == "1");
        CHECK(rig.keysDown() == "C-2");
        rig.letGoOfKey(60);
        CHECK(rig.tracksHeard() == "");
        rig.hit(60);
        CHECK(rig.slotsOn(3) == "C-2 - - -");
    }
}

TEST_CASE("on the Keytar, a note that both rows have turns its bottom key green, and a higher one its top key")
{
    MidiRig rig;
    const auto isDown = [&rig](float height, Key key) {
        const auto picture = rig.pictureOfKeys();
        const TwoRowLayout layout;
        const int y = juce::roundToInt(static_cast<float>(picture.getHeight()) * height);
        int pixels = 0;
        for (int x = 0; x < picture.getWidth(); ++x)
            if (picture.getPixelAt(x, y) == look::colour::active)
                pixels += layout.keyAt(juce::Point{x, y}.toFloat(), rig.keys().firstKey(),
                                       picture.getBounds().toFloat()) == key;
        return pixels > 2;
    };
    constexpr float inTopRow = 0.1f;
    constexpr float inBottomRow = 0.95f;
    rig.hit(60);
    CHECK(isDown(inBottomRow, Key(Pitch(60))));
    CHECK_FALSE(isDown(inTopRow, Key(Pitch(60), KeyRow::top)));
    rig.letGoOfKey(60);
    rig.hit(74); // The last bottom key in view is B-2, 71.
    CHECK(isDown(inTopRow, Key(Pitch(74), KeyRow::top)));
}

TEST_CASE("velocity 0 lets go, and a new hit without letting go starts the note again")
{
    MidiRig rig;
    rig.hit(48);
    rig.midi.send("Keyboard A", keyDown(48, 0));
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.cursor() == "1:2");
    rig.hit(50);
    rig.hit(50, 70);
    CHECK(rig.slotsOn(2) == "D-1 - - -");
    CHECK(rig.slotsOn(3) == "D-1 - - -");
    CHECK(rig.noteAt(0, 2)->velocity == Velocity(70));
    CHECK(rig.keysDown() == "D-1");
    rig.letGoOfKey(50);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.keysDown() == "");
    rig.letGoOfKey(50); // Once more, and one that never went down.
    rig.letGoOfKey(80);
    CHECK(rig.cursor() == "1:4");
}

TEST_CASE("All notes off ends the keys of that keyboard and of no other")
{
    for (const int controller : {120, 123}) {
        CAPTURE(controller);
        MidiRig rig;
        rig.app.workspace.setWriting(false);
        rig.hit(48);
        rig.midi.send("Keyboard A", keyDown(52, 100, 9));
        rig.hitOnB(55);
        CHECK(rig.tracksHeard() == "1 2 3");
        rig.midi.send("Keyboard A", juce::MidiMessage::controllerEvent(1, controller, 0));
        CHECK(rig.tracksHeard() == "3");
        CHECK(rig.keysDown() == "G-1");
    }
}

TEST_CASE("knobs, the clock and everything else change nothing in the song and sound nothing")
{
    using Message = juce::MidiMessage;
    MidiRig rig;
    const Song before = rig.app.editor.song();
    for (const auto& message :
         {Message::controllerEvent(1, 7, 0), Message::controllerEvent(1, 64, 127), Message::pitchWheel(1, 0),
          Message::programChange(1, 5), Message::channelPressureChange(1, 90), Message::aftertouchChange(1, 48, 90),
          Message::midiClock(), Message::midiStart(), Message::midiStop(), Message::midiContinue()})
        rig.midi.send("Keyboard A", message);
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK(rig.tracksHeard() == "");
}

TEST_CASE("the same key of two keyboards, or of two channels, is held until both are up")
{
    MidiRig rig;
    rig.hit(48);
    rig.hitOnB(48);
    rig.midi.send("Keyboard A", keyDown(48, 100, 2));
    rig.letGoOfKey(48);
    rig.letGoOnB(48);
    CHECK(rig.keysDown() == "C-1");
    CHECK(rig.cursor() == "1:1");
    rig.midi.send("Keyboard A", keyUp(48, 2));
    CHECK(rig.keysDown() == "");
    CHECK(rig.cursor() == "1:2");
    CHECK(rig.slotsOn(1) == "C-1 - - -");
}

TEST_CASE("a keyboard that sends every key on two channels plays four notes at once, as others do")
{
    for (const bool isWriting : {true, false}) {
        CAPTURE(isWriting);
        MidiRig rig;
        rig.app.workspace.setWriting(isWriting);
        for (const int number : {48, 52, 55, 59})
            for (const int channel : {1, 2})
                rig.midi.send("Keyboard A", keyDown(number, 100, channel));
        CHECK(rig.tracksHeard() == "1 2 3 4");
        CHECK(rig.keysDown() == "C-1 E-1 G-1 B-1");
        for (const int number : {48, 52, 55, 59})
            for (const int channel : {1, 2})
                rig.midi.send("Keyboard A", keyUp(number, channel));
        CHECK(rig.tracksHeard() == "");
        CHECK(rig.notesWritten() == (isWriting ? 4 : 0));
    }
}

TEST_CASE("a key that is held when the window goes behind ends its note, and new ones are silent until it comes back")
{
    for (const bool hasFocus : {true, false}) { // JUCE says nothing about the window when no part of it has the focus.
        CAPTURE(hasFocus);
        AppInFront front;
        MidiRig rig;
        if (!hasFocus)
            juce::Component::unfocusAllComponents();
        rig.hit(48);
        CHECK(rig.tracksHeard() == "1");
        AppInFront::set(false);
        rig.window.loseFocus();
        CHECK(rig.waitUntil([&rig] { return rig.tracksHeard().isEmpty(); }));
        CHECK(rig.keysDown() == "");

        const Song before = rig.app.editor.song();
        rig.hit(50);
        CHECK(rig.tracksHeard() == "");
        CHECK(rig.app.editor.song() == before);
        AppInFront::set(true);
        comeBack(rig);
        CHECK(rig.tracksHeard() == ""); // Both are still held.
        rig.letGoOfKey(48);
        rig.letGoOfKey(50);
        CHECK(rig.app.editor.song() == before);

        rig.hit(48);
        CHECK(rig.tracksHeard() == "1");
        CHECK(rig.slotsOn(2) == "C-1 - - -");
    }
}

TEST_CASE("a MIDI key hit while another program is in front is not written when it arrives after RibBit is back")
{
    AppInFront front;
    MidiRig rig;
    rig.cursorOn(1, 1);
    double now = 1000.0;
    rig.app.midi.clock = [&now] { return now; };
    rig.clock = at(1000);
    AppInFront::set(false);
    rig.window.loseFocus();
    deliverMessages(); // RibBit notices that it is behind.

    // The screen thread is busy while the person plays in the other program.
    rig.midi.sendOnly("Keyboard A", keyDown(48).withTimeStamp(now - 1.5));
    rig.midi.sendOnly("Keyboard A", keyUp(48).withTimeStamp(now - 1.4));

    rig.clock = at(1800);
    AppInFront::set(true);
    rig.window.comeInFront(); // RibBit is back, but has not noticed it yet.
    deliverMessages();
    CHECK(rig.slotsOn(1) == "- - - -");
    CHECK(rig.notesWritten() == 0);
    CHECK(rig.tracksHeard() == "");

    // A hit once RibBit has noticed that it is in front plays and writes again.
    rig.clock = at(2000);
    rig.midi.send("Keyboard A", keyDown(50, 90).withTimeStamp(now));
    rig.midi.send("Keyboard A", keyUp(50).withTimeStamp(now));
    CHECK(rig.slotsOn(1) == "D-1 - - -");
}

TEST_CASE("a MIDI key hit while RibBit is in front is written when the screen thread was busy")
{
    MidiRig rig;
    rig.cursorOn(1, 1);
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    rig.midi.sendOnly("Keyboard A", keyDown(48, 90).withTimeStamp(now - 0.4));
    rig.midi.sendOnly("Keyboard A", keyUp(48).withTimeStamp(now - 0.3));
    rig.clock = LiveEngine::Clock::time_point{std::chrono::milliseconds{1000}};
    deliverMessages();
    CHECK(rig.slotsOn(1) == "C-1 - - -");
    CHECK(rig.noteAt(0, 0)->velocity == Velocity(90));
    CHECK(rig.notesWritten() == 1);
}

TEST_CASE("a hit more than one second old from another program is not written after a busy screen moment")
{
    AppInFront front;
    MidiRig rig;
    rig.cursorOn(1, 1);
    double now = 1000.0;
    rig.app.midi.clock = [&now] { return now; };
    rig.clock = at(20'000);
    AppInFront::set(false);
    rig.window.loseFocus();
    rig.midi.sendOnly("Keyboard A", keyDown(48).withTimeStamp(now - 1.5));
    rig.midi.sendOnly("Keyboard A", keyUp(48).withTimeStamp(now - 1.4));
    AppInFront::set(true);
    rig.window.comeInFront();
    rig.clock = at(20'500);
    const Song before = rig.app.editor.song();
    deliverMessages();
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.slotsOn(1) == "- - - -");
    CHECK(rig.notesWritten() == 0);
}

TEST_CASE("a ten second old hit and one at the start before the keyboard area has the focus do nothing")
{
    AppInFront front;
    {
        MidiRig rig;
        rig.cursorOn(1, 1);
        double now = 1000.0;
        rig.app.midi.clock = [&now] { return now; };
        rig.clock = at(20'000);
        AppInFront::set(false);
        rig.window.loseFocus();
        rig.midi.sendOnly("Keyboard A", keyDown(48).withTimeStamp(now - 10.0));
        rig.midi.sendOnly("Keyboard A", keyUp(48).withTimeStamp(now - 9.9));
        AppInFront::set(true);
        rig.window.comeInFront();
        rig.clock = at(25'000);
        const Song before = rig.app.editor.song();
        deliverMessages();
        CHECK(rig.app.editor.song() == before);
        CHECK(rig.slotsOn(1) == "- - - -");
        CHECK(rig.notesWritten() == 0);
    }
    {
        MidiRig rig;
        rig.cursorOn(1, 1);
        double now = 1000.0;
        rig.app.midi.clock = [&now] { return now; };
        rig.clock = at(20'000);
        AppInFront::set(false); // Another program is in front before the area has had the focus.
        rig.midi.sendOnly("Keyboard A", keyDown(48).withTimeStamp(now - 10.0));
        rig.midi.sendOnly("Keyboard A", keyUp(48).withTimeStamp(now - 9.9));
        const Song before = rig.app.editor.song();
        AppInFront::set(true);
        rig.window.comeInFront();
        rig.clock = at(25'000);
        deliverMessages();
        CHECK(rig.app.editor.song() == before);
        CHECK(rig.slotsOn(1) == "- - - -");
        CHECK(rig.notesWritten() == 0);
    }
}

TEST_CASE("after a return without a focus callback, leaving again lets go of mouse, touch and letters together")
{
    AppInFront front;
    MidiRig rig;
    rig.clock = at(10'000);
    AppInFront::set(false);
    rig.window.loseFocus();
    deliverMessages();
    AppInFront::set(true);
    rig.window.comeInFront(); // No focus callback.

    rig.mouseOn(55);
    rig.touch(1, 52);
    rig.press('Z');
    REQUIRE(rig.tracksHeard() != "");
    REQUIRE(rig.app.workspace.hasOpenChord());

    AppInFront::set(false);
    rig.window.loseFocus();
    rig.clock = at(11'000);
    rig.waitForTimers();
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.keysDown() == "");
    CHECK_FALSE(rig.app.workspace.hasOpenChord());
}

TEST_CASE("a melody played during a busy moment of under one second keeps its steps")
{
    AppInFront front;
    MidiRig rig;
    double now = 1000.0;
    rig.app.midi.clock = [&now] { return now; };
    rig.clock = at(10'000);
    rig.midi.sendOnly("Keyboard A", keyDown(48, 50).withTimeStamp(now - 0.800));
    rig.midi.sendOnly("Keyboard A", keyDown(52, 60).withTimeStamp(now - 0.600));
    rig.midi.sendOnly("Keyboard A", keyUp(48).withTimeStamp(now - 0.560));
    rig.midi.sendOnly("Keyboard A", keyUp(52).withTimeStamp(now - 0.200));
    deliverMessages();
    REQUIRE(rig.slotsOn(1) == "C-1 - - -");
    REQUIRE(rig.slotsOn(2) == "E-1 - - -");
    CHECK(rig.noteAt(0, 1)->velocity == Velocity(60));
    CHECK(rig.undoAll() == 2);
}

TEST_CASE("hits at 999, 1000 and 1001 milliseconds count only up to the limit, and a late letting go ends")
{
    AppInFront front;
    MidiRig rig;
    double now = 1000.0;
    rig.app.midi.clock = [&now] { return now; };
    rig.clock = at(20'000);
    rig.app.workspace.setWriting(false);
    rig.midi.send("Keyboard A", keyDown(48).withTimeStamp(now - 0.999));
    CHECK(rig.tracksHeard() == "1");
    rig.midi.send("Keyboard A", keyUp(48).withTimeStamp(now));
    CHECK(rig.tracksHeard() == "");

    rig.midi.send("Keyboard A", keyDown(52).withTimeStamp(now - 1.000));
    CHECK(rig.tracksHeard() == "1");
    rig.midi.send("Keyboard A", keyUp(52).withTimeStamp(now));
    CHECK(rig.tracksHeard() == "");

    rig.midi.send("Keyboard A", keyDown(55).withTimeStamp(now - 1.001));
    CHECK(rig.tracksHeard() == "");
    rig.midi.send("Keyboard A", keyUp(55).withTimeStamp(now));

    rig.clock = at(20'000);
    rig.midi.send("Keyboard A", keyDown(60).withTimeStamp(now));
    CHECK(rig.tracksHeard() == "1");
    rig.clock = at(26'000);
    rig.midi.send("Keyboard A", keyUp(60).withTimeStamp(now - 5.0));
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.keysDown() == "");
}

TEST_CASE("a gap where RibBit sees neither leaving nor returning writes only a hit from the last second")
{
    AppInFront front;
    MidiRig rig;
    rig.cursorOn(1, 1);
    double now = 1000.0;
    rig.app.midi.clock = [&now] { return now; };
    rig.clock = at(20'000);
    AppInFront::set(false);
    rig.window.loseFocus();
    rig.midi.sendOnly("Keyboard A", keyDown(48, 80).withTimeStamp(now - 0.400));
    rig.midi.sendOnly("Keyboard A", keyDown(52, 90).withTimeStamp(now - 1.500));
    AppInFront::set(true);
    rig.window.comeInFront();
    rig.clock = at(20'500);
    deliverMessages();
    REQUIRE(rig.slotsOn(1) == "C-1 - - -");
    CHECK(rig.noteAt(0, 0)->velocity == Velocity(80));
    CHECK(rig.notesWritten() == 1);
}

TEST_CASE("Stop, the other kind of keys and another song end a MIDI key, and it stays silent until it is hit again")
{
    const std::vector<std::function<void(ChordRig&)>> events{playAndStop, swapKeys, openAnotherSong};
    for (std::size_t event = 0; event < events.size(); ++event) {
        CAPTURE(event);
        MidiRig rig;
        rig.app.workspace.setWriting(false);
        rig.hit(48);
        rig.hit(52);
        events.at(event)(rig);
        CHECK(rig.tracksHeard() == "");
        CHECK(rig.keysDown() == "");
        rig.letGoOfKey(48);
        rig.hit(48);
        CHECK(rig.tracksHeard() == "1");
        CHECK(rig.keysDown() == "C-1");
    }
}

TEST_CASE("another instrument, another cursor and Write leave a held MIDI key alone")
{
    MidiRig rig;
    REQUIRE(rig.app.workspace.change(addInstrument({.name = "Second"})));
    rig.app.workspace.setInstrument(InstrumentNumber(1));
    rig.app.workspace.setWriting(false);
    rig.hit(48);
    rig.app.workspace.setInstrument(InstrumentNumber(2));
    rig.cursorOn(9, 5);
    rig.app.workspace.setWriting(true);
    CHECK(rig.tracksHeard() == "1");
    rig.hit(50);
    CHECK(rig.tracksHeard() == "1 9");
    REQUIRE(rig.noteAt(8, 4) != nullptr);
    CHECK(rig.noteAt(8, 4)->instrument == InstrumentNumber(2));
    rig.letGoOfKey(48);
    CHECK(rig.tracksHeard() == "9");
}

TEST_CASE("a MIDI key whose number has no instrument does nothing at all")
{
    MidiRig rig;
    rig.hit(48);
    rig.app.workspace.setInstrument(InstrumentNumber(9));
    rig.hit(52);
    CHECK(rig.tracksHeard() == "1");
    CHECK(rig.keysDown() == "C-1");
    rig.letGoOfKey(48);
    CHECK(rig.cursor() == "1:2"); // The other one is still down, but does not count.
    CHECK(rig.slotsOn(1) == "C-1 - - -");
}

TEST_CASE("unplugging a keyboard ends its notes and leaves those of others")
{
    for (const bool isShort : {false, true}) {
        CAPTURE(isShort);
        MidiRig rig;
        rig.hit(48);
        rig.hitOnB(52);
        isShort ? rig.midi.unplugAndPlugIn("Keyboard A") : rig.midi.unplug("Keyboard A");
        CHECK(rig.tracksHeard() == "2");
        CHECK(rig.keysDown() == "E-1");
        CHECK(rig.cursor() == "1:1");
        rig.letGoOnB(52);
        CHECK(rig.cursor() == "1:2");
        CHECK(rig.slotsOn(1) == "C-1 E-1 - -");
        rig.hitOnB(55);
        CHECK(rig.slotsOn(2) == "G-1 - - -");
    }
}

TEST_CASE("while the song plays, a keyboard that is plugged in plays and writes, and unplugging ends only its own note")
{
    MidiRig rig;
    rig.midi.unplug("Keyboard A");
    rig.put(5, 0, noteWith(60, 127));
    rig.app.workspace.togglePlay();
    CHECK(rig.tracksHeard() == "6");
    for (const int step : {1, 2}) {
        CAPTURE(step);
        rig.midi.plugIn("Keyboard A");
        rig.hit(48);
        CHECK(rig.tracksHeard() == "1 6");
        CHECK(rig.slotsOn(step) == "C-1 - - -");
        rig.midi.unplug("Keyboard A");
        CHECK(rig.tracksHeard() == "6");
        CHECK(rig.keysDown() == "");
        CHECK(rig.app.workspace.isPlaying());
        CHECK(rig.cursor() == "1:" + std::to_string(step + 1));
    }
}

TEST_CASE("a keyboard that another program had works as soon as RibBit comes back to the front, without a restart")
{
    for (const bool hasFocus : {true, false}) { // JUCE says nothing about the window when no part of it has the focus.
        CAPTURE(hasFocus);
        AppInFront front;
        WritingRig rig;
        PretendKeyboards midi;
        midi.plugInWhileInUse("Keyboard A");
        rig.model.openMidi(midi.inputs());
        if (!hasFocus)
            juce::Component::unfocusAllComponents();
        Ear ear(rig.app.workspace);
        const auto goAndComeBack = [&] {
            AppInFront::set(false);
            rig.window.loseFocus();
            Rig::waitForTimers();
            AppInFront::set(true);
            comeBack(rig);
            Rig::waitForTimers();
            deliverMessages();
        };
        goAndComeBack();
        CHECK_FALSE(midi.isOpen("Keyboard A"));
        midi.useElsewhere("Keyboard A", false);
        goAndComeBack();
        REQUIRE(midi.isOpen("Keyboard A"));
        midi.send("Keyboard A", keyDown(48));
        CHECK(rig.slotsOn(1) == "C-1 - - -");
        CHECK(ear.message.isEmpty()); // It stood there once, at the start.
    }
}
