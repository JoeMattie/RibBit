#include "MidiRig.h"

#include <functional>

using namespace iconsequence;
using namespace iconsequence::test;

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
        MidiRig rig;
        if (!hasFocus)
            juce::Component::unfocusAllComponents();
        rig.hit(48);
        CHECK(rig.tracksHeard() == "1");
        rig.window.loseFocus();
        CHECK(rig.waitUntil([&rig] { return rig.tracksHeard().isEmpty(); }));
        CHECK(rig.keysDown() == "");

        const Song before = rig.app.editor.song();
        rig.hit(50);
        CHECK(rig.tracksHeard() == "");
        CHECK(rig.app.editor.song() == before);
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
    MidiRig rig;
    rig.cursorOn(1, 1);
    rig.clock = LiveEngine::Clock::time_point{std::chrono::milliseconds{1000}};
    rig.window.loseFocus();
    deliverMessages(); // RibBit notices that it is behind.

    // The screen thread is busy while the person plays in the other program.
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    rig.midi.sendOnly("Keyboard A", keyDown(48).withTimeStamp(now - 0.4));
    rig.midi.sendOnly("Keyboard A", keyUp(48).withTimeStamp(now - 0.3));

    rig.clock = LiveEngine::Clock::time_point{std::chrono::milliseconds{1800}};
    rig.window.comeInFront(); // RibBit is back, but has not noticed it yet.
    deliverMessages();
    CHECK(rig.slotsOn(1) == "- - - -");
    CHECK(rig.notesWritten() == 0);
    CHECK(rig.tracksHeard() == "");

    // A hit once RibBit has noticed that it is in front plays and writes again.
    rig.clock = LiveEngine::Clock::time_point{std::chrono::milliseconds{2000}};
    const double when = juce::Time::getMillisecondCounterHiRes() * 0.001;
    rig.midi.send("Keyboard A", keyDown(50, 90).withTimeStamp(when));
    rig.midi.send("Keyboard A", keyUp(50).withTimeStamp(when));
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
