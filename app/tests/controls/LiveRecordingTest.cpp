#include "RecordingRig.h"

#include "controls/ControlsArea.h"
#include "controls/LeftShelf.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "grid/GridArea.h"
#include "synth/instruments/Presets.h"
#include "tests/support/Songs.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Arp is on, and the pattern has 8 steps.
struct ArpRecordingRig : RecordingRig {
    explicit ArpRecordingRig(bool withRecord = true) : RecordingRig(8, withRecord)
    {
        REQUIRE(app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "arpeggio", "on")));
        deliverChanges();
    }

    /// What was held for the note on this step, or nothing when no note is there.
    std::vector<int> keysAt(int step, int track = 1) const
    {
        const Note* note = noteAt(track - 1, step - 1);
        std::vector<int> pitches;
        if (note != nullptr && !note->arp)
            pitches.push_back(note->pitch.value());
        for (std::size_t place = 0; note != nullptr && note->arp && place < ArpPitches::count; ++place)
            if (const auto semitones = note->arp->at(place))
                pitches.push_back(note->pitch.value() + *semitones);
        return pitches;
    }
};

/// The same without keys and pages, but with a sound that takes a while to the ears.
struct DelayedRig {
    explicit DelayedRig(double seconds) : delay(seconds)
    {
        engine.prepare(1000.0 * framesPerMillisecond, 480);
        editor.onChange = [this] { engine.setSong(editor.snapshot()); };
        editor.onChange();
        workspace.keyClock = [this] { return now; };
        workspace.setRecordOn(true);
        workspace.togglePlay();
    }

    void goTo(int milliseconds)
    {
        makeSound(engine, now, milliseconds - passed, [this] {
            if (heard.update(engine.playhead(), now, delay, engine.playheadInBackground()))
                heardChanges.sendSynchronousChangeMessage();
            workspace.hearSteps();
        });
        passed = milliseconds;
    }

    std::string steps() const { return stepsOf(editor.song(), 16); }

    double delay;
    LiveEngine::Clock::time_point now{std::chrono::seconds{1000}};
    int passed = 0;
    Editor editor;
    LiveEngine engine;
    HeardPlayhead heard;
    juce::ChangeBroadcaster heardChanges, songChanges;
    juce::PropertySet settings;
    Toggles toggles{settings};
    Workspace workspace{editor, engine, heard, heardChanges, songChanges, toggles};
};

} // namespace

TEST_CASE("each kind of keys writes a note where it is heard, and a stop where it is let go")
{
    struct Example {
        int steps, pressed, letGo, later;
        const char* expected;
    };
    const std::array examples{Example{1, 30, 90, 600, "n"}, // These three are from the spec.
                              Example{2, 80, 110, 1000, "-n"},
                              Example{8, 760, 1150, 3000, ".-....n."},
                              Example{8, 62, 312, 900, "n.-....."},   // Just before the middle of a step.
                              Example{8, 63, 313, 900, ".n.-...."}};  // Just after it.
    for (const Keys keys : {Keys::screen, Keys::letters, Keys::midi})
        for (const Example& example : examples) {
            CAPTURE(static_cast<int>(keys));
            CAPTURE(example.pressed);
            RecordingRig rig(example.steps);
            rig.play();
            rig.goTo(example.pressed);
            rig.press(keys);
            rig.goTo(example.letGo);
            rig.letGo(keys);
            rig.goTo(example.later);
            CHECK(rig.steps() == example.expected);
            const int step = static_cast<int>(std::string(example.expected).find('n'));
            CHECK(rig.noteAt(0, step)->pitch == Pitch{48});
        }
}

TEST_CASE("a recording has the same notes with the metronome on and off")
{
    for (const Keys keys : {Keys::screen, Keys::letters, Keys::midi}) {
        CAPTURE(static_cast<int>(keys));
        const auto recordedWith = [keys](bool isMetronomeOn) {
            RecordingRig rig(8);
            rig.app.workspace.setMetronomeOn(isMetronomeOn);
            rig.play();
            for (const auto& [pressed, letGo] : {std::pair{5, 180}, {490, 700}, {1610, 1700}}) {
                rig.goTo(pressed);
                rig.press(keys);
                rig.goTo(letGo);
                rig.letGo(keys);
            }
            rig.goTo(3000);
            CHECK(rig.steps() == "n-..nn-.");
            return rig.app.workspace.shownSlots().slots;
        };
        CHECK(recordedWith(true) == recordedWith(false));
    }
}

TEST_CASE("a recording leaves the automation notes on their steps, and they change the sound of what is played")
{
    RecordingRig rig{8};
    const AutomationNote dull{.changes = {{"instrument.1.cutoff", 400.0}}};
    const AutomationNote muted{.changes = {{"track.1.mute", std::string{"on"}}}};
    REQUIRE(rig.app.editor.apply(setAutomationNote(0, {0, 2}, dull)).ok());
    REQUIRE(rig.app.editor.apply(setAutomationNote(0, {0, 4}, muted)).ok());
    rig.deliverChanges();
    const Automation automation = rig.app.workspace.shownAutomation();
    REQUIRE(automation.size() == 2);

    rig.play();
    rig.goTo(2 * stepMilliseconds + 20); // On the step of an automation note.
    rig.press(Keys::screen);
    rig.wait(50);
    CHECK(rig.levelOf(1) > 0.001f);
    rig.letGo(Keys::screen);
    rig.goTo(5 * stepMilliseconds + 20);
    rig.press(Keys::screen);
    rig.wait(50);
    CHECK(rig.levelOf(1) < 0.001f);
    rig.letGo(Keys::screen);
    rig.goTo(7 * stepMilliseconds);
    rig.app.workspace.togglePlay();

    CHECK(rig.steps() == "..n-.n-.");
    CHECK(rig.app.workspace.shownAutomation() == automation);
    rig.app.workspace.undo();
    CHECK(rig.steps() == "........");
    CHECK(rig.app.workspace.shownAutomation() == automation);
}

TEST_CASE("a MIDI key counts from when it was hit, and with how hard")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(260);
    const double hit = rig.secondsNow();
    rig.goTo(700); // The screen was busy.
    rig.midi.sendOnly("Keyboard A", keyDown(48, 33).withTimeStamp(hit));
    rig.midi.send("Keyboard A", keyUp(48).withTimeStamp(hit + 0.250));
    CHECK(rig.steps() == "..n.-...");
    CHECK(rig.noteAt(0, 2)->velocity == Velocity{33});
}

TEST_CASE("with Keytar on, a MIDI key records the note that it plays there")
{
    RecordingRig rig(8);
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    rig.play();
    for (const auto& [number, pressed, letGo] : {std::tuple{55, 5, 180}, {49, 490, 700}}) {
        rig.goTo(pressed);
        rig.midi.send("Keyboard A", keyDown(number).withTimeStamp(rig.secondsNow()));
        rig.goTo(letGo);
        rig.midi.send("Keyboard A", keyUp(number).withTimeStamp(rig.secondsNow()));
    }
    rig.goTo(3000);
    CHECK(rig.steps() == "n-..n.-.");
    CHECK(rig.noteAt(0, 0)->pitch == Pitch{52}); // The 5th white key from the first C, a semitone each.
    CHECK(rig.noteAt(0, 4)->pitch == Pitch{53}); // 5 semitones above the first C.
}

TEST_CASE("a key counts for the step that comes out of the speakers, however late that is")
{
    for (const int delay : {0, 12, 200, 700}) {
        CAPTURE(delay);
        DelayedRig rig(delay / 1000.0);
        rig.goTo(delay + 3 * stepMilliseconds + 20);
        const Press press = rig.workspace.pressKey(Pitch{48});
        rig.goTo(delay + 5 * stepMilliseconds + 20);
        rig.workspace.letGo(press);
        rig.goTo(delay + 9 * stepMilliseconds);
        CHECK(rig.steps() == "...n.-..........");
    }
}

TEST_CASE("before the first step is heard, a key counts for that one")
{
    DelayedRig rig(0.4);
    rig.goTo(50);
    const Press press = rig.workspace.pressKey(Pitch{48});
    rig.goTo(400 + 2 * stepMilliseconds);
    rig.workspace.letGo(press);
    CHECK(rig.steps() == "n.-.............");
}

TEST_CASE("with Shuffle, a key counts for the step that is nearest to where it is heard")
{
    struct Example {
        int pressed, letGo;
        const char* expected;
    };
    // Step 2 begins at 175 instead of 125 and step 4 at 425, so the middles are at 87.5, 212.5 and 337.5.
    for (const Example& example : {Example{80, 205, "n-......"}, Example{95, 220, ".n-....."},
                                   Example{330, 345, "..n-...."}}) {
        CAPTURE(example.pressed);
        RecordingRig rig(8);
        REQUIRE(rig.app.workspace.change(setShuffle(Shuffle{80})));
        rig.play();
        rig.goTo(example.pressed);
        rig.touch(1, 48);
        rig.goTo(example.letGo);
        rig.lift(1);
        rig.goTo(700);
        CHECK(rig.steps() == example.expected);
    }
}

TEST_CASE("a new tempo and a jump of the sound clock move the steps, and the keys follow")
{
    DelayedRig rig(0);
    rig.goTo(2 * stepMilliseconds + 60);
    REQUIRE(rig.workspace.change(setTempo(Tempo{60}))); // Step 3 has 65 ms left, which now take 130.
    rig.goTo(2 * stepMilliseconds + 60 + 130 + 250 + 20); // Step 5 has just begun.
    Press press = rig.workspace.pressKey(Pitch{48});
    rig.goTo(rig.passed + 250);
    rig.workspace.letGo(press);
    CHECK(rig.steps() == "....n-..........");

    rig.now += std::chrono::seconds{2}; // The sound was interrupted.
    rig.goTo(rig.passed + 500);
    press = rig.workspace.pressKey(Pitch{50});
    rig.goTo(rig.passed + 250);
    rig.workspace.letGo(press);
    CHECK(rig.steps() == "....n-.n-.......");
}

TEST_CASE("at half speed a key counts for the step that is heard, also when the speed changes on the way")
{
    for (const int delay : {0, 200}) {
        CAPTURE(delay);
        DelayedRig rig(delay / 1000.0);
        const auto playKey = [&rig, delay](int from, int to) {
            rig.goTo(delay + from);
            const Press press = rig.workspace.pressKey(Pitch{48});
            rig.goTo(delay + to);
            rig.workspace.letGo(press);
        };
        rig.workspace.setHalfSpeed(true); // Each step takes 250 ms.
        playKey(620, 880);                // Just before the middle of step 3, and just after that of step 4.
        rig.goTo(1100);
        CHECK(rig.steps() == "..n.-...........");

        rig.workspace.setHalfSpeed(false); // Step 5 has 150 ms left, which now take 75.
        playKey(1175 + 125 + 20, 1175 + 3 * 125 + 20);
        rig.goTo(delay + 2000);
        CHECK(rig.steps() == "..n.-.n.-.......");
    }
}

TEST_CASE("with Reverse on, each kind of keys writes a note where it is heard, and no stop")
{
    struct Example {
        int pressed, letGo;
        const char* expected;
    };
    const std::array examples{Example{260, 400, ".....n.."},
                              Example{187, 300, "......n."},   // Just before the middle of a step.
                              Example{188, 210, ".....n.."}}; // Just after it. The key is up before the note is there.
    for (const Keys keys : {Keys::screen, Keys::letters, Keys::midi})
        for (const Example& example : examples) {
            CAPTURE(static_cast<int>(keys));
            CAPTURE(example.pressed);
            RecordingRig rig(8);
            rig.app.workspace.setReverse(Reverse::notes);
            rig.play();
            rig.goTo(example.pressed);
            rig.press(keys);
            rig.wait(10);
            CHECK(rig.levelOf(1) > silent);
            rig.goTo(example.letGo);
            rig.letGo(keys);
            rig.goTo(3000);
            CHECK(rig.steps() == example.expected);
            rig.app.workspace.undo();
            CHECK(rig.app.editor.song() == rig.before);
        }
}

TEST_CASE("Reverse during a recording turns it around, and all of it is one Undo step")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(260);
    rig.touch(1, 48);
    rig.goTo(400); // On step 4 for 25 ms.
    rig.app.workspace.setReverse(Reverse::notes);
    CHECK(rig.app.workspace.isRecording());
    rig.goTo(430);
    rig.lift(1);
    rig.goTo(560); // Step 3 began at 425 ms and step 2 at 550 ms.
    rig.touch(1, 52);
    rig.goTo(700);
    rig.lift(1);
    rig.goTo(710); // On step 1 for 35 ms.
    rig.app.workspace.setReverse(Reverse::off);
    rig.goTo(1500);
    REQUIRE(rig.steps() == ".nn.....");
    CHECK(rig.noteAt(0, 1)->pitch == Pitch{52});
    CHECK(rig.noteAt(0, 2)->pitch == Pitch{48});
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("while the kept sound plays, nothing is recorded, and the app says so once")
{
    const juce::String why = "Record writes nothing while Reverse is red.";
    RecordingRig rig(8);
    Ear ear{rig.app.workspace};
    rig.app.workspace.setReverse(Reverse::sound);
    CHECK(ear.message.isEmpty());
    rig.play();
    CHECK(ear.message == why);
    ear.message = {};
    rig.goTo(300);
    rig.touch(1, 48);
    rig.wait(10);
    CHECK(rig.levelOf(1) > silent); // Keys sound over it.
    rig.goTo(600);
    CHECK(rig.app.engine.playhead().state == PlayState::playing);
    rig.lift(1);
    rig.goTo(3000);
    CHECK(rig.app.editor.song() == rig.before);
    CHECK_FALSE(rig.app.workspace.isRecording());
    CHECK(rig.app.workspace.isRecordOn());
    CHECK(ear.message.isEmpty());

    rig.app.workspace.setReverse(Reverse::notes); // Now it goes on by itself.
    CHECK(rig.app.workspace.isRecording());
    rig.touch(1, 48);
    rig.goTo(3300);
    rig.lift(1);
    rig.goTo(4000);
    CHECK(rig.app.editor.song() != rig.before);
}

TEST_CASE("the kept sound ends a recording, and what is written so far is one Undo step")
{
    for (const auto mode : {Reverse::off, Reverse::notes}) {
        CAPTURE(static_cast<int>(mode));
        RecordingRig rig(8);
        Ear ear{rig.app.workspace};
        rig.app.workspace.setReverse(mode);
        rig.play();
        rig.goTo(260);
        rig.touch(1, 48);
        rig.goTo(400);
        rig.app.workspace.setReverse(Reverse::sound);
        CHECK(ear.message == "Record writes nothing while Reverse is red.");
        CHECK_FALSE(rig.app.workspace.hasOpenTake());
        const Song written = rig.app.editor.song();
        CHECK(rig.noteAt(0, mode == Reverse::off ? 2 : 5)->pitch == Pitch{48});
        rig.lift(1);
        rig.goTo(3000);
        CHECK(rig.app.editor.song() == written);
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE("with Reverse on and Rec. wipes, old notes go from the first key on, and are not heard")
{
    RecordingRig rig(8);
    for (const int step : {0, 1, 4, 6})
        rig.put(0, step, oldNote);
    rig.app.toggles.set(Toggle::recordingWipes, true);
    rig.app.workspace.setReverse(Reverse::notes);
    rig.play();
    rig.goTo(260); // On step 6. The old note on step 7 has been heard.
    rig.touch(1, 48);
    rig.goTo(300);
    rig.lift(1);
    rig.goTo(755);
    CHECK(rig.levelOf(1) < silent); // The old note of step 2.
    rig.goTo(800);
    CHECK(rig.steps() == "o....no.");
    rig.app.workspace.setRecordOn(false);
    rig.goTo(3000);
    CHECK(rig.steps() == "o....no.");
}

TEST_CASE("old notes stay, except where a new one lands on one")
{
    RecordingRig rig(8);
    rig.put(0, 2, oldNote);
    rig.put(0, 5, oldNote);
    rig.put(0, 7, Stop{});
    rig.put(1, 3, oldNote);
    rig.play();
    rig.goTo(130);
    rig.touch(1, 48);
    rig.goTo(500);
    rig.lift(1); // The old note on step 3 has ended the new one.
    CHECK(rig.steps() == ".no..o.-");
    rig.goTo(630);
    rig.touch(1, 50);
    rig.goTo(980);
    rig.lift(1); // The stop on step 8 is there already.
    rig.goTo(2000);
    CHECK(rig.steps() == ".no..n.-");
    CHECK(rig.steps(2) == "...o....");
}

TEST_CASE("one Undo takes back all that was recorded and changed meanwhile, and Redo brings it back")
{
    RecordingRig rig(8);
    rig.put(0, 2, oldNote);
    rig.play();
    for (const int at : {10, 260, 510}) {
        rig.goTo(at);
        rig.touch(1, 48 + at / 250);
        rig.goTo(at + 125);
        rig.lift(1);
    }
    REQUIRE(rig.app.workspace.change(setTempo(Tempo{121})));
    CHECK(rig.steps() == "n-n-n-..");
    const Song recorded = rig.app.editor.song();

    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
    CHECK_FALSE(rig.app.workspace.isRecordOn());
    CHECK(rig.app.workspace.isPlaying());
    rig.app.workspace.redo();
    CHECK(rig.app.editor.song() == recorded);
    CHECK_FALSE(rig.app.workspace.isRecordOn());
    rig.app.workspace.undo();
    rig.app.workspace.undo();
    CHECK(rig.steps() == "........"); // The step before is the old note.
}

TEST_CASE("Undo while nothing is recorded yet turns recording off, and leaves what was there before")
{
    for (const bool withWaitingNote : {false, true}) {
        CAPTURE(withWaitingNote);
        RecordingRig rig(8);
        rig.put(0, 2, oldNote);
        rig.play();
        rig.goTo(120);
        if (withWaitingNote)
            rig.touch(1, 48);
        rig.app.workspace.undo();
        rig.goTo(300);
        CHECK_FALSE(rig.app.workspace.isRecordOn());
        CHECK(rig.app.editor.song() == rig.before);
        rig.app.workspace.undo();
        CHECK(rig.steps() == "........");
    }
}

TEST_CASE("notes that are played without a gap are all written")
{
    for (const Keys keys : {Keys::screen, Keys::letters, Keys::midi}) {
        CAPTURE(static_cast<int>(keys));
        RecordingRig rig(8);
        rig.play();
        rig.goTo(10);
        rig.press(keys);
        rig.goTo(260);
        rig.press(keys, true); // The first key goes up a little later.
        rig.goTo(300);
        rig.letGo(keys);
        rig.goTo(480);
        rig.letGo(keys, true);
        rig.goTo(510);
        CHECK(rig.steps() == "n.n.-...");
        CHECK(rig.noteAt(0, 0)->pitch == Pitch{48});
        CHECK(rig.noteAt(0, 2)->pitch == Pitch{52});
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE("keys that come together are a chord by pitch, and each one has its own stop")
{
    for (const Keys keys : {Keys::screen, Keys::letters, Keys::midi}) {
        CAPTURE(static_cast<int>(keys));
        RecordingRig rig(8);
        rig.play();
        rig.goTo(10);
        rig.press(keys, true); // The higher one comes first.
        rig.goTo(40);
        rig.press(keys);
        CHECK(rig.levelOf(1) > silent);
        CHECK(rig.levelOf(2) > silent);
        rig.goTo(260);
        rig.letGo(keys);
        rig.goTo(385);
        rig.letGo(keys, true);
        rig.goTo(510);
        CHECK(rig.steps(1) == "n.-.....");
        CHECK(rig.noteAt(0, 0)->pitch == Pitch{48});
        CHECK(rig.steps(2) == "n..-....");
        CHECK(rig.noteAt(1, 0)->pitch == Pitch{52});
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE("a chord is not torn when its keys come before and after the middle between two steps")
{
    for (const int first : {50, 180}) {
        CAPTURE(first);
        RecordingRig rig(8);
        rig.play();
        rig.goTo(first);
        rig.touch(1, 48);
        rig.goTo(first + 20);
        rig.touch(2, 52);
        rig.goTo(first + 40);
        rig.touch(3, 55);
        rig.goTo(first + 200);
        for (const int track : {1, 2, 3})
            CHECK(rig.steps(track) == (first == 50 ? "n......." : ".n......"));
    }
}

TEST_CASE("a key that is added to held ones takes the next free row on its own step, and nothing moves")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 60);
    rig.goTo(260);
    rig.touch(2, 48);
    rig.goTo(510);
    rig.touch(3, 55);
    rig.goTo(700);
    CHECK(rig.steps(1) == "n.......");
    CHECK(rig.steps(2) == "..n.....");
    CHECK(rig.steps(3) == "....n...");
    rig.lift(2);
    rig.goTo(760);
    rig.touch(2, 50); // The second row is free again.
    rig.goTo(910);
    CHECK(rig.steps(2) == "..n...n.");
    CHECK(rig.steps(4) == "........");
}

TEST_CASE("keys that overlap for up to 100 ms are a melody on one row, and for longer they are a chord")
{
    for (const int overlap : {90, 160}) {
        CAPTURE(overlap);
        const bool isMelody = overlap == 90;
        RecordingRig rig(8);
        rig.play();
        rig.goTo(10);
        rig.touch(1, 48);
        rig.goTo(260);
        rig.touch(2, 52);
        CHECK(rig.steps() == "n......."); // Not clear yet.
        rig.goTo(260 + overlap);
        rig.lift(1);
        rig.goTo(510);
        rig.lift(2);
        CHECK(rig.steps(1) == (isMelody ? "n.n.-..." : "n..-...."));
        CHECK(rig.steps(2) == (isMelody ? "........" : "..n.-..."));
    }
}

TEST_CASE("the next note of a melody is heard once, and not what stood in its place")
{
    RecordingRig rig(8);
    rig.put(0, 4, oldNote);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.goTo(440);
    rig.touch(2, 52); // For step 5. It sounds on the second row, because the first one is taken.
    rig.goTo(460);
    rig.lift(1);
    rig.goTo(850);
    CHECK(rig.steps(1) == "n...n...");
    CHECK(rig.levelOf(1) <= silent);
    CHECK(rig.levelOf(2) > silent);
}

TEST_CASE("chords without a gap between them are written on the same rows")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.touch(3, 55);
    rig.goTo(240);
    rig.touch(4, 50);
    rig.touch(5, 53);
    rig.goTo(270);
    for (const int finger : {1, 2, 3})
        rig.lift(finger);
    rig.goTo(480);
    rig.lift(4);
    rig.lift(5);
    rig.goTo(510);
    CHECK(rig.steps(1) == "n.n.-...");
    CHECK(rig.steps(2) == "n.n.-...");
    CHECK(rig.steps(3) == "n.-....."); // Its key had no other one after it.
    CHECK(rig.steps(4) == "........");
}

TEST_CASE("a key that stays down keeps its row and its stop when another key goes to a new one")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48); // C
    rig.goTo(260);
    rig.touch(2, 52); // E
    rig.goTo(500);
    rig.touch(3, 53); // F, just before E goes up.
    rig.goTo(560);
    rig.lift(2);
    rig.goTo(700);
    rig.lift(3);
    rig.goTo(900);
    rig.lift(1);
    rig.goTo(950);
    CHECK(rig.steps(1) == "n......-");
    CHECK(rig.steps(2) == "..n.n.-.");
    CHECK(rig.steps(3) == "........");
    REQUIRE(rig.noteAt(0, 0) != nullptr);
    REQUIRE(rig.noteAt(1, 2) != nullptr);
    REQUIRE(rig.noteAt(1, 4) != nullptr);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch{48});
    CHECK(rig.noteAt(1, 2)->pitch == Pitch{52});
    CHECK(rig.noteAt(1, 4)->pitch == Pitch{53});
}

TEST_CASE("C E G to C F G keeps C and G on their rows and gives F the row of E")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.touch(3, 55);
    rig.goTo(260);
    rig.touch(4, 53);
    rig.goTo(320);
    rig.lift(2);
    rig.goTo(700);
    rig.lift(4);
    rig.goTo(800);
    rig.lift(1);
    rig.goTo(900);
    rig.lift(3);
    rig.goTo(950);
    CHECK(rig.steps(1) == "n.....-.");
    CHECK(rig.steps(2) == "n.n...-.");
    CHECK(rig.steps(3) == "n......-");
    CHECK(rig.steps(4) == "........");
    REQUIRE(rig.noteAt(1, 0) != nullptr);
    REQUIRE(rig.noteAt(1, 2) != nullptr);
    CHECK(rig.noteAt(1, 0)->pitch == Pitch{52});
    CHECK(rig.noteAt(1, 2)->pitch == Pitch{53});
}

TEST_CASE("C E G to D F A takes the three old rows when the old keys go up one after another")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.touch(3, 55);
    rig.goTo(260);
    rig.touch(4, 50);
    rig.touch(5, 53);
    rig.touch(6, 57);
    rig.goTo(280);
    rig.lift(1);
    rig.goTo(305);
    rig.lift(2);
    rig.goTo(330);
    rig.lift(3);
    rig.goTo(760);
    rig.lift(4);
    rig.lift(5);
    rig.lift(6);
    rig.goTo(850);
    CHECK(rig.steps(1) == "n.n...-.");
    CHECK(rig.steps(2) == "n.n...-.");
    CHECK(rig.steps(3) == "n.n...-.");
    CHECK(rig.steps(4) == "........");
    REQUIRE(rig.noteAt(0, 2) != nullptr);
    REQUIRE(rig.noteAt(1, 2) != nullptr);
    REQUIRE(rig.noteAt(2, 2) != nullptr);
    CHECK(rig.noteAt(0, 2)->pitch == Pitch{50});
    CHECK(rig.noteAt(1, 2)->pitch == Pitch{53});
    CHECK(rig.noteAt(2, 2)->pitch == Pitch{57});
}

TEST_CASE("with four keys held, a key that goes to a new one gives its row and the others keep theirs")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.touch(3, 55);
    rig.touch(4, 59);
    rig.goTo(260);
    rig.touch(5, 53);
    rig.goTo(320);
    rig.lift(2);
    rig.goTo(500);
    rig.lift(5);
    rig.goTo(630);
    rig.lift(1);
    rig.goTo(760);
    rig.lift(3);
    rig.goTo(890);
    rig.lift(4);
    rig.goTo(950);
    CHECK(rig.steps(1) == "n....-..");
    CHECK(rig.steps(2) == "n.n.-...");
    CHECK(rig.steps(3) == "n.....-.");
    CHECK(rig.steps(4) == "n......-");
    REQUIRE(rig.noteAt(1, 2) != nullptr);
    CHECK(rig.noteAt(1, 2)->pitch == Pitch{53});
}

TEST_CASE("over a held key, a short note without a gap before it goes on that row and ends for good")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.goTo(260);
    rig.touch(2, 52);
    rig.goTo(500);
    rig.touch(3, 53);
    rig.goTo(530);
    rig.lift(2);
    rig.goTo(560);
    rig.lift(3); // Before it would be clear by itself that it is no note of a chord.
    rig.goTo(940);
    CHECK(rig.steps(1) == "n.......");
    CHECK(rig.steps(2) == "..n.n-..");
    CHECK(rig.steps(3) == "........");
    rig.app.engine.takeLevels();
    rig.wait(10);
    const auto levels = rig.app.engine.takeLevels().tracks;
    CHECK(levels.at(0) > silent);
    CHECK(levels.at(1) <= silent);
    CHECK(levels.at(2) <= silent);
}

TEST_CASE("when three keys change to three others, each new one is heard as soon as a track is free")
{
    RecordingRig rig(8);
    const auto send = [&rig](const juce::MidiMessage& message) {
        rig.midi.send("Keyboard A", juce::MidiMessage(message).withTimeStamp(rig.secondsNow()));
    };
    rig.play();
    rig.goTo(10);
    for (const int number : {48, 52, 55})
        send(keyDown(number, 4)); // Much quieter than the next ones.
    rig.goTo(260);
    for (const int number : {50, 53, 57})
        send(keyDown(number, 127));
    rig.goTo(280);
    const float loud = rig.levelOf(4) / 2;
    REQUIRE(rig.levelOf(1) < loud);
    REQUIRE(rig.levelOf(2) < loud);
    send(keyUp(48));
    rig.wait(20);
    CHECK(rig.levelOf(1) > loud);
    send(keyUp(52));
    rig.wait(10);
    CHECK(rig.levelOf(2) > loud);
    send(keyUp(55));
    rig.goTo(440);
    for (const int track : {1, 2, 3})
        CHECK(rig.steps(track) == "n.n.....");
}

TEST_CASE("a key from before the recording decides nothing about the first ones in it")
{
    RecordingRig rig(8, false);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48); // Written on step 1, where the cursor is.
    rig.goTo(240);
    rig.app.workspace.setRecordOn(true);
    rig.goTo(260);
    rig.touch(2, 55);
    rig.goTo(280);
    rig.lift(1);
    rig.goTo(300);
    rig.touch(3, 52);
    rig.goTo(510);
    rig.lift(2);
    rig.lift(3);
    rig.goTo(600);
    CHECK(rig.steps(1) == "n.n.-...");
    CHECK(rig.noteAt(0, 2)->pitch == Pitch{52});
    CHECK(rig.steps(2) == "..n.-...");
    CHECK(rig.noteAt(1, 2)->pitch == Pitch{55});
}

TEST_CASE("a fifth key is silent and not written, and a free row takes the next one")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    for (int finger = 1; finger <= 5; ++finger)
        rig.touch(finger, 46 + 2 * finger);
    rig.goTo(260);
    for (int track = 1; track <= 4; ++track) {
        CHECK(rig.steps(track) == "n.......");
        CHECK(rig.noteAt(track - 1, 0)->pitch == Pitch{46 + 2 * track});
    }
    rig.lift(5);
    rig.lift(2);
    rig.goTo(510);
    rig.touch(2, 59);
    rig.goTo(700);
    CHECK(rig.steps(2) == "n.-.n...");
    CHECK(rig.steps(5) == "........");
}

TEST_CASE("a chord replaces what is in its slots on every row, and the other rows keep theirs")
{
    RecordingRig rig(8);
    for (const int track : {0, 1, 2})
        rig.put(track, 0, oldNote);
    rig.put(1, 4, oldNote);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.goTo(260);
    rig.lift(1);
    rig.goTo(700);
    rig.lift(2); // The old note of step 5 has ended it.
    rig.goTo(800);
    CHECK(rig.steps(1) == "n.-.....");
    CHECK(rig.steps(2) == "n...o...");
    CHECK(rig.steps(3) == "o.......");
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("the same pitch from two keys is one note")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.press(Keys::midi);
    rig.press(Keys::screen);
    rig.goTo(260);
    rig.letGo(Keys::midi);
    rig.letGo(Keys::screen);
    rig.goTo(385);
    CHECK(rig.steps(1) == "n.-.....");
    CHECK(rig.steps(2) == "........");
}

TEST_CASE("Stop, Record and Write let go of every key of a chord, also right after it was played")
{
    for (const int end : {30, 260}) {
        CAPTURE(end);
        RecordingRig rig(8);
        auto& workspace = rig.app.workspace;
        rig.play();
        rig.goTo(10);
        rig.touch(1, 48);
        rig.touch(2, 52);
        rig.goTo(end);
        SUBCASE("Stop")
        {
            workspace.togglePlay();
        }
        SUBCASE("Record")
        {
            workspace.setRecordOn(false);
        }
        SUBCASE("Write")
        {
            workspace.setWriting(false);
        }
        rig.goTo(end + 250);
        rig.lift(1);
        rig.lift(2);
        for (const int track : {1, 2})
            CHECK(rig.steps(track) == (end == 30 ? "n-......" : "n.-....."));
    }
}

TEST_CASE("Undo also takes back a key that has just come, and what is still held writes nothing after it")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.goTo(150);
    rig.touch(2, 52);
    rig.goTo(170);
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
    rig.goTo(300);
    rig.lift(1);
    rig.lift(2);
    rig.goTo(600);
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("when the cursor has gone to another row, the next key lets go of the whole chord before it")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.goTo(200);
    rig.cursorOn(5, 1);
    rig.goTo(260);
    rig.touch(3, 55);
    rig.goTo(400);
    CHECK(rig.steps(1) == "n.-.....");
    CHECK(rig.steps(2) == "n.-.....");
    CHECK(rig.steps(5) == "..n.....");
}

TEST_CASE("with Arp on, keys that come together are recorded as one arp note, which the last of them ends")
{
    for (const Keys keys : {Keys::screen, Keys::letters, Keys::midi}) {
        CAPTURE(static_cast<int>(keys));
        ArpRecordingRig rig;
        rig.play();
        rig.goTo(10);
        rig.press(keys, true); // The higher one comes first.
        rig.goTo(40);
        rig.press(keys);
        CHECK(rig.levelOf(1) > silent);
        CHECK(rig.levelOf(2) <= silent);
        CHECK(rig.steps() == "........"); // Not clear yet.
        rig.goTo(260);
        rig.letGo(keys);
        rig.goTo(385);
        rig.letGo(keys, true);
        rig.goTo(510);
        CHECK(rig.steps() == "n..-....");
        CHECK(rig.keysAt(1) == std::vector{48, 52});
        CHECK(rig.steps(2) == "........");
        rig.goTo(600);
        CHECK(rig.levelOf(1) <= silent);
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE("an arp note is not torn between two steps, and a chord that is only tapped is one as well")
{
    for (const int first : {50, 180}) {
        CAPTURE(first);
        ArpRecordingRig rig;
        rig.play();
        rig.goTo(first);
        rig.touch(1, 55);
        rig.goTo(first + 20);
        rig.touch(2, 48);
        rig.goTo(first + 40);
        rig.touch(3, 52);
        SUBCASE("held")
        {
            rig.goTo(first + 200);
        }
        SUBCASE("tapped")
        {
            for (const int finger : {3, 1, 2})
                rig.lift(finger);
            rig.goTo(first + 200);
            CHECK(rig.steps() == (first == 50 ? "n-......" : ".n-....."));
        }
        const int step = first == 50 ? 1 : 2;
        CHECK(rig.keysAt(step) == std::vector{48, 52, 55});
        CHECK(std::ranges::count(rig.steps(), 'n') == 1);
    }
}

TEST_CASE("a key that is added to an arp note writes the whole chord again on its own step")
{
    ArpRecordingRig rig;
    rig.play();
    rig.goTo(10);
    rig.touch(1, 60);
    rig.touch(2, 64);
    rig.goTo(260);
    rig.touch(3, 48);
    rig.goTo(420);
    CHECK(rig.app.workspace.heldArpNote() == *rig.noteAt(0, 2));
    rig.lift(2);
    rig.lift(3);
    rig.goTo(510);
    rig.lift(1);
    rig.goTo(700);
    CHECK(rig.steps() == "n.n.-...");
    CHECK(rig.keysAt(1) == std::vector{60, 64});
    CHECK(rig.keysAt(3) == std::vector{48, 60, 64});
    CHECK_FALSE(rig.app.workspace.heldArpNote());
}

TEST_CASE("with Arp on, a melody stays plain notes, and the next chord takes the place of the one before it")
{
    ArpRecordingRig melody;
    melody.play();
    melody.goTo(10);
    melody.touch(1, 48);
    melody.goTo(260);
    melody.touch(2, 52);
    melody.goTo(350);
    melody.lift(1);
    melody.goTo(510);
    melody.lift(2);
    CHECK(melody.steps() == "n.n.-...");
    CHECK(melody.keysAt(1) == std::vector{48});
    CHECK(melody.keysAt(3) == std::vector{52});

    ArpRecordingRig chords;
    chords.play();
    chords.goTo(10);
    chords.touch(1, 48);
    chords.touch(2, 52);
    chords.goTo(240);
    chords.touch(4, 50);
    chords.touch(5, 53);
    chords.goTo(270);
    chords.lift(1);
    chords.lift(2);
    chords.goTo(480);
    chords.lift(4);
    chords.lift(5);
    chords.goTo(510);
    CHECK(chords.steps() == "n.n.-...");
    CHECK(chords.keysAt(1) == std::vector{48, 52});
    CHECK(chords.keysAt(3) == std::vector{50, 53});
    CHECK(chords.steps(2) == "........");
}

TEST_CASE("an arp note that is recorded after a pause has only its own keys")
{
    ArpRecordingRig rig;
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.goTo(210);
    rig.lift(1);
    rig.lift(2);
    rig.goTo(510);
    rig.touch(1, 50);
    rig.touch(2, 57);
    rig.goTo(710);
    rig.lift(1);
    rig.lift(2);
    rig.goTo(900);
    CHECK(rig.steps() == "n.-.n.-.");
    CHECK(rig.keysAt(1) == std::vector{48, 52});
    CHECK(rig.keysAt(5) == std::vector{50, 57});
}

TEST_CASE("an arp note from before the recording decides nothing about the first keys in it")
{
    ArpRecordingRig rig(false);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48); // Written on step 1, where the cursor is.
    rig.touch(2, 52);
    rig.goTo(240);
    rig.cursorOn(3, 1);
    rig.app.workspace.setRecordOn(true);
    rig.goTo(260);
    rig.touch(3, 55);
    rig.touch(4, 60);
    rig.goTo(400);
    CHECK(rig.levelOf(1) > silent); // The old one goes on.
    CHECK(rig.levelOf(3) > silent);
    rig.lift(1);
    rig.lift(2);
    rig.goTo(490);
    CHECK(rig.levelOf(1) <= silent);
    CHECK(rig.levelOf(3) > silent);
    rig.goTo(510);
    rig.lift(3);
    rig.lift(4);
    rig.goTo(700);
    CHECK(rig.steps(1) == "n.......");
    CHECK(rig.keysAt(1) == std::vector{48, 52});
    CHECK(rig.steps(3) == "..n.-...");
    CHECK(rig.keysAt(3, 3) == std::vector{55, 60});
    CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());
}

TEST_CASE("a recorded key that has to wait for a row does not sound on that of an arp note from before")
{
    ArpRecordingRig rig(false);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.goTo(240);
    REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "arpeggio", "off")));
    rig.deliverChanges();
    rig.app.workspace.setRecordOn(true);
    rig.goTo(260);
    for (const int finger : {3, 4, 5, 6})
        rig.touch(finger, 52 + 2 * finger); // Three rows are free, so the last key is silent.
    rig.goTo(270);
    rig.lift(3); // Now it has the row of this one, which would be over at 375 ms.
    rig.goTo(480);
    CHECK(rig.levelOf(2) > silent);
    rig.goTo(510);
    for (int finger = 1; finger <= 6; ++finger)
        rig.lift(finger);
    rig.goTo(700);
    CHECK(rig.steps(1) == "n.n-....");
    CHECK(rig.keysAt(3) == std::vector{58});
    for (const int track : {2, 3, 4}) {
        CAPTURE(track);
        CHECK(rig.steps(track) == "..n.-...");
        CHECK(rig.keysAt(3, track) == std::vector{56 + 2 * track});
        CHECK(rig.levelOf(track) <= silent);
    }
    CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());
}

TEST_CASE("a finger that slides within an arp note writes the new chord on the step where it does")
{
    ArpRecordingRig rig;
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.goTo(260);
    rig.touch(2, 53);
    rig.goTo(510);
    rig.lift(1);
    rig.touch(2, 55); // Alone now, so it leaves the chord.
    rig.goTo(760);
    rig.lift(2);
    rig.goTo(900);
    CHECK(rig.steps() == "n.n.n.-.");
    CHECK(rig.keysAt(1) == std::vector{48, 52});
    CHECK(rig.keysAt(3) == std::vector{48, 53});
    CHECK(rig.keysAt(5) == std::vector{55});
}

TEST_CASE("with Arp on, a finger that slides on at once writes a plain note on each step, and none of them together")
{
    ArpRecordingRig rig;
    rig.play();
    rig.goTo(40);
    rig.touch(1, 48);
    rig.goTo(80); // It still waits for others that come together with it.
    rig.touch(1, 50);
    rig.goTo(510);
    rig.lift(1);
    rig.goTo(700);
    CHECK(rig.steps() == "nn..-...");
    CHECK(rig.keysAt(1) == std::vector{48});
    CHECK(rig.keysAt(2) == std::vector{50});
}

TEST_CASE("an arp note that is played early is heard once, and not what stood in its place")
{
    const auto levelsWith = [](bool isOldNoteThere) {
        ArpRecordingRig rig;
        if (isOldNoteThere)
            rig.put(0, 4, oldNote);
        rig.play();
        rig.goTo(440);
        rig.touch(1, 60);
        rig.touch(2, 67);
        std::vector<float> levels;
        while (levels.size() < 40)
            levels.push_back(rig.levelOf(1));
        CHECK(rig.keysAt(5) == std::vector{60, 67});
        CHECK(levels.back() > silent);
        return levels;
    };
    CHECK(levelsWith(true) == levelsWith(false));
}

TEST_CASE("Stop, Record and Write end an arp note, also right after it was played")
{
    for (const int end : {30, 260}) {
        CAPTURE(end);
        ArpRecordingRig rig;
        rig.play();
        rig.goTo(10);
        rig.touch(1, 48);
        rig.touch(2, 52);
        rig.goTo(end);
        SUBCASE("Stop")
        {
            rig.app.workspace.togglePlay();
        }
        SUBCASE("Record")
        {
            rig.app.workspace.setRecordOn(false);
        }
        SUBCASE("Write")
        {
            rig.app.workspace.setWriting(false);
        }
        rig.goTo(end + 250);
        rig.lift(1);
        rig.lift(2);
        CHECK(rig.steps() == (end == 30 ? "n-......" : "n.-....."));
        CHECK(rig.keysAt(1) == std::vector{48, 52});
        rig.wait(300);
        CHECK(rig.levelOf(1) <= silent);
    }
}

TEST_CASE("an arp note is heard up to its stop when the recording ends right after it")
{
    ArpRecordingRig rig;
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.goTo(30);
    SUBCASE("Record goes off")
    {
        rig.app.workspace.setRecordOn(false);
    }
    SUBCASE("Write goes off")
    {
        rig.app.workspace.setWriting(false);
    }
    SUBCASE("a key is played on another row")
    {
        rig.cursorOn(3, 1);
        rig.touch(3, 60);
    }
    rig.goTo(110);
    CHECK(rig.levelOf(1) > silent);
    rig.goTo(400);
    CHECK(rig.levelOf(1) <= silent);
    CHECK(rig.steps() == "n-......");
}

TEST_CASE("whatever keys come and go in a recording with Arp on, none of them sounds on")
{
    ArpRecordingRig rig;
    rig.play();
    juce::Random dice{595};
    int now = 0;
    for (int event = 1; event <= 600; ++event) {
        rig.goTo(now += dice.nextInt(140));
        const int finger = 1 + dice.nextInt(7);
        if (dice.nextInt(5) < 2)
            rig.lift(finger);
        else
            rig.touch(finger, 48 + dice.nextInt(12)); // Or it slides there.
        if (event % 60 != 0)
            continue;
        for (int each = 1; each <= 7; ++each)
            rig.lift(each);
        REQUIRE_FALSE(rig.app.workspace.hasHeldNoteOwners());
        REQUIRE_FALSE(rig.app.workspace.heldArpNote());
    }
    for (int track = 2; track < trackCount; ++track)
        CHECK(rig.steps(track) == "........");
}

TEST_CASE("a key belongs to the row of the cursor, and one on another row lets go of the first")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.cursorOn(3, 1);
    rig.goTo(135);
    rig.touch(2, 52);
    CHECK(rig.steps(1) == "n-......");
    CHECK(rig.levelOf(3) > silent);
    rig.goTo(260);
    rig.lift(1); // It has ended already.
    CHECK(rig.levelOf(3) > silent);
    rig.goTo(385);
    rig.lift(2);
    CHECK(rig.steps(1) == "n-......");
    CHECK(rig.steps(3) == ".n.-....");
}

TEST_CASE("while recording, the cursor goes along its row with the playhead")
{
    RecordingRig rig(8);
    auto& workspace = rig.app.workspace;
    workspace.select(SlotRect::wholeTrack(0));
    rig.play();
    rig.goTo(10);
    CHECK(rig.cursor() == "1:1");
    CHECK(workspace.selection() == SlotRect::single({0, 0}));
    rig.goTo(260);
    CHECK(rig.cursor() == "1:3");
    rig.cursorOn(3, 8);
    rig.goTo(385);
    CHECK(rig.cursor() == "3:4");
    CHECK(workspace.selection() == SlotRect::single({2, 3}));
    rig.goTo(1010); // The pattern begins again.
    CHECK(rig.cursor() == "3:1");

    SUBCASE("until the music stops")
    {
        workspace.togglePlay();
    }
    SUBCASE("until Record is off")
    {
        workspace.setRecordOn(false);
    }
    SUBCASE("turning Write off leaves Follow on")
    {
        workspace.setWriting(false);
        rig.goTo(1300);
        CHECK(rig.cursor() == "3:3");
        return;
    }
    rig.goTo(1300);
    CHECK(rig.cursor() == "3:1");
}

TEST_CASE("the cursor follows with the sound that comes out of the speakers")
{
    DelayedRig rig(0.2);
    rig.goTo(310); // Step 3 is made, and step 1 is heard.
    CHECK(rig.workspace.cursor() == SlotPosition{0, 0});
    rig.goTo(340);
    CHECK(rig.workspace.cursor() == SlotPosition{0, 1});
}

TEST_CASE("the cursor waits while something is dragged, and while the screen shows a pattern that does not play")
{
    RecordingRig rig(8);
    rig.openTwoColumns();
    auto& workspace = rig.app.workspace;
    rig.cursorOn(1, 1);
    workspace.setRecordOn(true);
    rig.play();
    rig.goTo(10);

    SUBCASE("a drag")
    {
        workspace.setDragging(true);
        rig.goTo(260);
        CHECK(rig.cursor() == "1:1");
        workspace.setDragging(false);
        CHECK(rig.cursor() == "1:3");
    }
    SUBCASE("another pattern")
    {
        workspace.turnTo(1);
        rig.goTo(260);
        CHECK_FALSE(workspace.cursorFollows());
        CHECK(rig.cursor() == "1:1");
        rig.cursorOn(3, 5);
        rig.goTo(385);
        CHECK(rig.cursor() == "3:5");
    }
}

TEST_CASE("while recording, Velocity is for the next key and not for the notes that the cursor passes")
{
    RecordingRig rig(8);
    auto& workspace = rig.app.workspace;
    rig.put(0, 2, oldNote);
    rig.put(1, 2, oldNote);
    rig.play();
    rig.goTo(260);
    REQUIRE(workspace.noteAtCursor() == oldNote);
    workspace.setVelocity(Velocity{40});
    workspace.setVelocity(Velocity{50});
    CHECK(rig.app.editor.song() == rig.before);

    workspace.select(SlotRect::single({1, 2})); // As the arrow keys do.
    CHECK(workspace.velocity() == Velocity{50});
    rig.goTo(510);
    rig.touch(1, 48);
    rig.goTo(640);
    rig.lift(1);
    CHECK(rig.steps(2) == "..o.n-..");
    CHECK(rig.noteAt(1, 4)->velocity == Velocity{50});

    rig.cursorOn(1, 3); // A tap still shows the velocity of its note.
    CHECK(workspace.velocity() == oldNote.velocity);
}

TEST_CASE("tools for selected slots are grey while recording, so that they do not flicker with the notes on the way")
{
    RecordingRig rig(8);
    auto& workspace = rig.app.workspace;
    rig.put(0, 0, oldNote);
    LeftShelf shelf{rig.app};
    ControlsArea controls{rig.app};
    const auto enabled = [&] {
        juce::StringArray titles;
        for (const char* title : {"Delete notes", "Clone notes", "Clone notes to the right", "Select between two slots",
                                  "Transpose up a semitone", "Step forward", "Pattern break", "Stop note"})
            if (find(shelf, title).isEnabled())
                titles.add(title);
        for (const char* title : {"Glide", "Cut", "Copy", "Select all"})
            if (find(controls, title).isEnabled())
                titles.add(title);
        return titles;
    };
    const auto all = enabled();
    CHECK(all.size() == 12);
    CHECK(workspace.isNoteSelected());

    rig.play();
    for (const int at : {10, 130, 1010}) {
        CAPTURE(at);
        rig.goTo(at);
        CHECK(enabled() == juce::StringArray{"Pattern break", "Stop note"});
        CHECK_FALSE(workspace.isNoteSelected()); // For Set notes.
    }
    workspace.setRecordOn(false);
    CHECK(enabled() == all);
    CHECK(workspace.isNoteSelected());
}

TEST_CASE("while the cursor follows, no key changes the notes on its way, and Paste, Break and Stop note still work")
{
    using juce::KeyPress;
    constexpr int command = juce::ModifierKeys::commandModifier, shift = juce::ModifierKeys::shiftModifier;
    RecordingRig rig(8);
    auto& workspace = rig.app.workspace;
    rig.app.toggles.setComputerKeysPlayNotes(false); // Or the lower rows of letters belong to the piano.
    for (int step = 0; step < rig.length; ++step)
        rig.put(0, step, oldNote);
    rig.put(1, 0, Stop{});
    rig.cursorOn(2, 1);
    workspace.copy();

    GridArea grid{rig.app};
    LeftShelf shelf{rig.app, letterOnUsKeyboard};
    const auto place = layout::areaBounds().shelf;
    shelf.setSize(place.getWidth(), place.getHeight());
    const auto pressOnShelf = [&shelf](int letter) {
        CHECK(shelf.windowKeys().keyPressed(KeyPress{letter}, nullptr) == (letter != 'w'));
        shelf.windowKeys().keyStateChanged(false, nullptr);
    };
    shelf.windowKeys().isKeyDown = [](int) { return false; };

    rig.play();
    rig.cursorOn(1, 6);
    rig.goTo(260);
    const auto nothingHappened = [&] {
        return rig.app.editor.song() == rig.before && workspace.selection() == SlotRect::single({0, 2}) &&
               !workspace.isHalfDone() && !workspace.isCarrying();
    };
    REQUIRE(nothingHappened());

    SUBCASE("keys of the grid")
    {
        for (const KeyPress& key :
             {KeyPress{KeyPress::deleteKey}, KeyPress{KeyPress::backspaceKey}, KeyPress{'x', command, 0},
              KeyPress{'c', command, 0}, KeyPress{'a', command, 0}, KeyPress{KeyPress::leftKey},
              KeyPress{KeyPress::rightKey}, KeyPress{KeyPress::rightKey, shift, 0},
              KeyPress{KeyPress::downKey, shift, 0}}) {
            CAPTURE(key.getTextDescription());
            CHECK(grid.keyPressed(key, nullptr));
            CHECK(nothingHappened());
        }
        CHECK(grid.keyPressed(KeyPress{'v', command, 0}, nullptr));
        CHECK(rig.steps() == "oo-ooooo"); // Neither Cut nor Copy has replaced what was copied before.
    }
    SUBCASE("keys of the shelf")
    {
        for (const char letter : std::string("12345qweasdfgzxcvb")) {
            CAPTURE(letter);
            pressOnShelf(letter);
            CHECK(nothingHappened());
        }
        pressOnShelf('t');
        CHECK(rig.steps() == "oo-ooooo");
        rig.goTo(385);
        pressOnShelf('r');
        CHECK(std::holds_alternative<PatternBreak>(rig.at(0, 3)));
    }
    SUBCASE("and all work again when the recording ends")
    {
        workspace.setRecordOn(false);
        CHECK(grid.keyPressed(KeyPress{KeyPress::deleteKey}, nullptr));
        CHECK(rig.steps() == "oo.ooooo");
    }
}

TEST_CASE("what still waits for its step is written before the back is in view, and no part of an Undo step there")
{
    RecordingRig rig(8);
    auto& workspace = rig.app.workspace;
    rig.play();
    rig.goTo(3 * stepMilliseconds - 40);
    rig.press(Keys::screen);
    CHECK(rig.steps() == "........");
    workspace.showSide(PatternSide::automation);
    CHECK(rig.steps() == "...n-...");
    workspace.putAutomationNote({1, 6});
    rig.goTo(6 * stepMilliseconds);
    CHECK(rig.steps() == "...n-...");

    workspace.undo();
    CHECK(workspace.shownAutomation().empty());
    CHECK(rig.steps() == "...n-...");
    workspace.undo();
    CHECK(rig.steps() == "........");
}

TEST_CASE("a note stays armed while the song goes on after a recording, and its changes are Undo steps of their own")
{
    RecordingRig rig(8);
    auto& workspace = rig.app.workspace;
    rig.play();
    rig.goTo(3 * stepMilliseconds - 40);
    rig.press(Keys::screen);
    REQUIRE(workspace.cursorFollows());
    workspace.showSide(PatternSide::automation);
    workspace.setRecordOn(false);
    workspace.putAutomationNote({1, 6});
    workspace.setArmed(true);
    REQUIRE(workspace.isArmed());

    rig.goTo(10 * stepMilliseconds + 20); // The pattern has come round, and the playhead was at the armed note.
    CHECK(workspace.isArmed());
    CHECK(rig.cursor() == "2:7");
    const auto changes = [&] { return workspace.shownAutomation().at({1, 6}).changes; };
    workspace.moveControl(*ControlName::from("track.3.volume"), 40.0);
    CHECK(changes().size() == 1);

    workspace.undo();
    CHECK(changes().empty());
    CHECK(rig.steps() == "...n-...");
    workspace.undo();
    CHECK(workspace.shownAutomation().empty());
    CHECK(rig.steps() == "...n-...");
    workspace.undo();
    CHECK(rig.steps() == "........");
}

TEST_CASE("turning the pattern over ends a recording and its key while the cursor keeps following")
{
    RecordingRig rig(8);
    auto& workspace = rig.app.workspace;
    LeftShelf shelf{rig.app};
    rig.play();
    rig.goTo(2 * stepMilliseconds + 20);
    rig.press(Keys::screen);
    rig.goTo(3 * stepMilliseconds + 10);
    REQUIRE(workspace.cursorFollows());

    workspace.showSide(PatternSide::automation);
    CHECK_FALSE(workspace.isRecording());
    CHECK(workspace.cursorFollows());
    CHECK(rig.cursor() == "1:4");
    workspace.putAutomationNote({1, 6});
    deliverMessages();
    CHECK_FALSE(find(shelf, "Delete notes").isEnabled());
    rig.goTo(5 * stepMilliseconds + 20);
    CHECK(rig.cursor() == "2:6");
    rig.letGo(Keys::screen);
    rig.press(Keys::screen, true); // It is only heard.
    rig.wait(50);
    rig.letGo(Keys::screen, true);
    CHECK(rig.steps() == "..n-....");
    CHECK(rig.steps(2) == "........");

    workspace.undo();
    CHECK(workspace.shownAutomation().empty());
    CHECK(rig.steps() == "..n-....");
    workspace.undo();
    CHECK(rig.steps() == "........");
}

TEST_CASE("a key is heard while it is held as if nothing were written, and later passes play what was recorded")
{
    const auto play = [](bool isRecording) {
        RecordingRig rig(8, isRecording);
        rig.app.workspace.setWriting(isRecording);
        rig.play();
        rig.goTo(100);
        rig.touch(1, 48); // For step 2, which begins at 125.
        std::vector<float> levels;
        for (int block = 0; block < 50; ++block)
            levels.push_back(rig.levelOf(1));
        CHECK(levels.back() > silent);
        rig.goTo(620);
        rig.lift(1); // For step 6, which begins at 625.
        rig.goTo(1110);
        CHECK(rig.levelOf(1) <= silent);
        rig.goTo(1150);
        CHECK((rig.levelOf(1) > silent) == isRecording);
        rig.goTo(1950);
        CHECK(rig.levelOf(1) <= silent);
        return levels;
    };
    CHECK(play(true) == play(false));
}

TEST_CASE("without Record, Write or playback, keys do what they always did")
{
    SUBCASE("Record is off")
    {
        RecordingRig rig(8, false);
        rig.play();
        rig.goTo(300);
        rig.touch(1, 48);
        rig.lift(1);
        rig.goTo(600);
        CHECK(rig.steps() == "n.......");
        CHECK(rig.cursor() == "1:2");
    }
    SUBCASE("Write is off")
    {
        RecordingRig rig(8);
        rig.app.workspace.setWriting(false);
        rig.play();
        rig.goTo(300);
        rig.touch(1, 48);
        rig.goTo(600);
        rig.lift(1);
        CHECK(rig.steps() == "........");
        CHECK_FALSE(rig.app.editor.groupChangedSong());
    }
    SUBCASE("nothing plays")
    {
        RecordingRig rig(8);
        rig.touch(1, 48);
        rig.lift(1);
        CHECK(rig.steps() == "n.......");
        CHECK(rig.cursor() == "1:2");
    }
}

TEST_CASE("Stop, Record and Write each end the recording and its key, and what comes then is another undo step")
{
    enum class End { stop, record, write };
    for (const End end : {End::stop, End::record, End::write}) {
        CAPTURE(static_cast<int>(end));
        RecordingRig rig(8);
        auto& workspace = rig.app.workspace;
        rig.play();
        rig.goTo(10);
        rig.touch(1, 48);
        rig.goTo(300);
        switch (end) {
        case End::stop: workspace.togglePlay(); break;
        case End::record: workspace.setRecordOn(false); break;
        case End::write: workspace.setWriting(false); break;
        }
        CHECK_FALSE(workspace.isRecording());
        CHECK(rig.steps() == "n.-.....");
        rig.goTo(600);
        CHECK(rig.levelOf(1) <= silent);
        rig.lift(1);

        const Song recorded = rig.app.editor.song();
        REQUIRE(workspace.change(setTempo(Tempo{90})));
        workspace.undo();
        CHECK(rig.app.editor.song() == recorded);
        workspace.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE("a short last note is written with its stop, also when the recording ends right after it")
{
    enum class End { stop, record, write };
    struct Example {
        int pressed;
        const char* expected;
    };
    for (const End end : {End::stop, End::record, End::write})
        for (const Example& example : {Example{10, "n-......"}, Example{80, ".n-....."}, Example{955, "n-......"}}) {
            CAPTURE(static_cast<int>(end));
            CAPTURE(example.pressed);
            RecordingRig rig(8);
            auto& workspace = rig.app.workspace;
            rig.play();
            rig.goTo(example.pressed);
            rig.touch(1, 48);
            rig.goTo(example.pressed + 10);
            rig.lift(1);
            rig.goTo(example.pressed + 20);
            switch (end) {
            case End::stop: workspace.togglePlay(); break;
            case End::record: workspace.setRecordOn(false); break;
            case End::write: workspace.setWriting(false); break;
            }
            rig.goTo(1300);
            CHECK(rig.steps() == example.expected);
            workspace.undo();
            CHECK(rig.app.editor.song() == rig.before);
        }
}

TEST_CASE("a note that still waits when the recording ends belongs to it")
{
    RecordingRig rig(8);
    auto& workspace = rig.app.workspace;
    rig.play();
    rig.goTo(330);
    rig.touch(1, 48); // For step 4, which begins at 375.
    std::string expected = "...n-...";

    SUBCASE("and is written on its step")
    {
        workspace.setRecordOn(false);
        CHECK(rig.steps() == "........");
        REQUIRE(workspace.change(setSlot(0, {4, 0}, Stop{})));
        rig.goTo(700);
    }
    SUBCASE("or at once, where the song would have gone, when that stops")
    {
        workspace.togglePlay();
    }
    SUBCASE("which goes on when it is started again before that")
    {
        workspace.setRecordOn(false);
        workspace.setRecordOn(true);
        rig.lift(1);
        rig.goTo(510);
        rig.touch(1, 50);
        rig.goTo(620);
        rig.lift(1);
        rig.goTo(700);
        expected = "...nn-..";
    }
    CHECK(rig.steps() == expected);
    workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("Undo drops a note that still waits when the recording has ended")
{
    RecordingRig rig(8);
    rig.put(0, 2, oldNote);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.goTo(130);
    rig.lift(1);
    rig.goTo(330);
    rig.touch(1, 48);
    rig.app.workspace.setRecordOn(false);
    rig.app.workspace.undo();
    rig.goTo(700);
    CHECK(rig.app.editor.song() == rig.before);
    rig.app.workspace.undo();
    CHECK(rig.steps() == "........");
}

TEST_CASE("each time that the song plays is a recording of its own")
{
    RecordingRig rig(8);
    for (const int pitch : {48, 50}) {
        rig.app.toggles.set(Toggle::playFromPatternStart, true);
        rig.play();
        rig.goTo(pitch == 48 ? 10 : 510);
        rig.touch(1, pitch);
        rig.goTo(pitch == 48 ? 130 : 630);
        rig.lift(1);
        rig.app.workspace.togglePlay();
        rig.goTo(1000);
    }
    CHECK(rig.steps() == "n-..n-..");
    rig.app.workspace.undo();
    CHECK(rig.steps() == "n-......");
    rig.app.workspace.undo();
    CHECK(rig.steps() == "........");
}

TEST_CASE("notes that Shift and an arrow key carry during a recording erase nothing on their way, and keys only sound")
{
    RecordingRig rig(8);
    rig.put(0, 2, oldNote);
    rig.put(0, 3, Stop{});
    rig.play();
    rig.cursorOn(1, 3);
    rig.app.workspace.carrySelection({.steps = 1});
    CHECK(rig.steps() == "...o....");
    rig.app.workspace.carrySelection({.steps = 1});
    CHECK(rig.steps() == "...-o...");

    rig.goTo(10);
    rig.touch(1, 48);
    CHECK(rig.levelOf(1) > silent);
    rig.goTo(300);
    rig.lift(1);
    CHECK(rig.steps() == "...-o...");

    SUBCASE("Escape puts them back")
    {
        rig.app.workspace.putCarriedBack();
        CHECK(rig.app.editor.song() == rig.before);
    }
    SUBCASE("they stay, and one Undo takes back all")
    {
        rig.app.workspace.dropCarried();
        rig.goTo(630);
        rig.touch(1, 48);
        rig.goTo(700);
        rig.lift(1);
        rig.goTo(760);
        CHECK(rig.steps() == "...-on-.");
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE("a key that is held through a jump gets its stop where the song goes on")
{
    RecordingRig rig;
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
    rig.app.workspace.tapSlot({0, 16});
    rig.goTo(300);
    rig.lift(1);
    rig.goTo(600);
    CHECK(rig.steps() == "n" + std::string(16, '.') + "-" + std::string(14, '.')); // From step 17 on.
    rig.touch(1, 48);
    rig.goTo(850);
    rig.lift(1);
    rig.goTo(900);
    CHECK(rig.steps() == "n" + std::string(16, '.') + "-..n.-" + std::string(9, '.'));
}

TEST_CASE("a short note right before a jump gets its stop where the song goes on, and one that waits is written there")
{
    struct Example {
        int pressed;
        std::string expected;
    };
    const std::string upToStep17(16, '.');
    for (const Example& example : {Example{10, "n" + upToStep17.substr(1) + "-."}, Example{80, upToStep17 + "n-"}}) {
        CAPTURE(example.pressed);
        RecordingRig rig;
        rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
        rig.play();
        rig.goTo(example.pressed);
        rig.touch(1, 48);
        rig.goTo(example.pressed + 10);
        rig.lift(1);
        rig.goTo(example.pressed + 20);
        rig.app.workspace.tapSlot({0, 16});
        rig.goTo(600);
        CHECK(rig.steps().substr(0, 18) == example.expected);
    }
}

TEST_CASE("a key that is held while its pattern is taken out of the song makes no new one")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.goTo(200);
    REQUIRE(rig.app.workspace.change(removeFromColumn({0, 0})));
    rig.goTo(300);
    rig.lift(1);
    rig.goTo(600);
    CHECK_FALSE(rig.app.editor.song().order.at(0).at(0));
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("a stop comes after an old glide note, which carries the key on")
{
    RecordingRig rig(8);
    rig.put(0, 2, Note{.pitch = Pitch{52}, .glide = true});
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.goTo(260);
    rig.lift(1);
    CHECK(rig.steps() == "n.~.....");
    CHECK(rig.levelOf(1) > silent);
    rig.goTo(380);
    CHECK(rig.steps() == "n.~-....");
    rig.goTo(700);
    CHECK(rig.levelOf(1) <= silent);
}

TEST_CASE("a longer note on one of the same recording also takes away the stop of that one")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.touch(1, 48);
    rig.goTo(130);
    rig.lift(1);
    CHECK(rig.steps() == "n-......");
    rig.goTo(1010);
    rig.touch(1, 50);
    rig.goTo(1510);
    rig.lift(1);
    CHECK(rig.steps() == "n...-...");
}

TEST_CASE("a note goes to the pattern that is heard, and makes one where there is none")
{
    RecordingRig rig(8);
    rig.openTwoColumns();
    rig.app.workspace.change(setSlot(0, {0, 8}, PatternBreak{}));
    rig.app.workspace.change(setSlot(1, {0, 8}, PatternBreak{}));
    rig.cursorOn(tracksInPattern + 1, 1);
    rig.app.workspace.setRecordOn(true);
    rig.play();
    rig.goTo(950); // Nearer to the first step of the second column.
    rig.touch(1, 48);
    rig.goTo(1130);
    rig.lift(1);
    CHECK(rig.steps(tracksInPattern + 1, 0) == "........");
    CHECK(rig.steps(tracksInPattern + 1, 1) == "n-......");
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("a row without a pattern is recorded like one with a blank pattern, and one Undo takes the new ones away")
{
    struct Recorded {
        std::vector<std::array<float, trackCount>> levels; ///< Of each 10 ms.
        SlotGrid slots;
    };
    const auto record = [](bool hasPatterns, Keys keys, int track, bool isArp, bool wipes) {
        const auto rig = std::make_unique<RecordingRig>(8);
        auto& workspace = rig->app.workspace;
        REQUIRE(workspace.openSong(hasPatterns ? songWithFourPatterns() : songOf({.id = patternWithNumber(0)})).ok());
        rig->put(tracksInPattern - 1, rig->length, PatternBreak{});
        REQUIRE(workspace.change(setInstrumentControl(InstrumentNumber{1}, "arpeggio", isArp ? "on" : "off")));
        rig->app.toggles.set(Toggle::recordingWipes, wipes);
        rig->cursorOn(track, 1);
        workspace.setWriting(true);
        workspace.setRecordOn(true);
        rig->play();

        Recorded take;
        auto hearUntil = [&, now = 0](int end) mutable {
            for (; now < end; now += 10) {
                rig->app.engine.takeLevels();
                rig->wait(10);
                take.levels.push_back(rig->app.engine.takeLevels().tracks);
            }
        };
        hearUntil(10);
        rig->press(keys);
        hearUntil(30);
        rig->press(keys, true);
        hearUntil(300);
        rig->letGo(keys);
        rig->letGo(keys, true);
        hearUntil(490);
        rig->press(keys);
        hearUntil(620);
        rig->letGo(keys);
        hearUntil(1130); // The second time round, after the first two keys.
        rig->press(keys, true);
        hearUntil(1260);
        rig->cursorOn(track == trackCount ? tracksInPattern + 1 : track + tracksInPattern, 1);
        rig->press(keys); // On yet another row, while a key is still held.
        hearUntil(1500);
        rig->letGo(keys);
        rig->letGo(keys, true);
        hearUntil(3000);

        take.slots = workspace.shownSlots();
        CHECK(workspace.isRecording());
        CHECK(rig->app.editor.song().patterns.size() == (hasPatterns ? 4u : 3u));
        workspace.undo();
        CHECK(rig->app.editor.song() == rig->before);
        return take;
    };
    for (const auto& [keys, track] : {std::pair{Keys::screen, 5}, {Keys::letters, 9}, {Keys::midi, trackCount}})
        for (const bool isArp : {false, true})
            for (const bool wipes : {false, true}) {
                CAPTURE(track);
                CAPTURE(isArp);
                CAPTURE(wipes);
                const Recorded blank = record(true, keys, track, isArp, wipes);
                const Recorded none = record(false, keys, track, isArp, wipes);
                CHECK_FALSE(blank.slots == SlotGrid{});
                CHECK(none.slots == blank.slots);
                const bool soundsSame = none.levels == blank.levels; // Nobody wants to read all of these numbers.
                CHECK(soundsSame);
            }
}

TEST_CASE("what is recorded in a row without a pattern leaves alone what the pointer does on another row")
{
    for (const bool hasPatterns : {true, false}) {
        CAPTURE(hasPatterns);
        RecordingRig rig(8);
        auto& workspace = rig.app.workspace;
        REQUIRE(workspace.openSong(hasPatterns ? songWithFourPatterns() : songOf({.id = patternWithNumber(0)})).ok());
        rig.put(tracksInPattern - 1, rig.length, PatternBreak{});
        rig.put(0, 6, oldNote);
        rig.cursorOn(5, 1);
        workspace.setWriting(true);
        workspace.setRecordOn(true);
        GridArea grid{rig.app};
        grid.setSize(layout::areaBounds().grid.getWidth(), layout::areaBounds().grid.getHeight());
        HiddenWindow window{grid};
        auto turnUp = [&, when = 5000]() mutable {
            juce::MouseWheelDetails up{};
            up.deltaY = 60.0f / 256.0f; // One notch on Windows. On a Mac, any movement is one.
            window.turnWheelAt(grid, grid.slotPlaces().slot({0, 6}).getCentre(), up, when += 50);
            rig.deliverChanges();
            return rig.noteAt(0, 6)->pitch.value();
        };
        rig.play();
        rig.goTo(10);
        rig.touch(1, 48);
        workspace.select(SlotRect::single({0, 6}));
        const int first = turnUp();
        CHECK(first > oldNote.pitch.value());
        rig.goTo(140); // The recorded note is written.
        rig.lift(1);
        rig.goTo(260);
        rig.deliverChanges();
        CHECK(rig.steps(5) == "n-......");
        CHECK(rig.cursor() == "1:3"); // The selection followed the recording.
        CHECK(turnUp() == first);
        rig.waitForTimers(200);
        workspace.select(SlotRect::single({0, 6}));
        CHECK(turnUp() > first);
    }
}

TEST_CASE("while something is dragged on the grid, a key is only heard")
{
    RecordingRig rig(8);
    rig.play();
    rig.goTo(10);
    rig.app.workspace.setDragging(true);
    rig.touch(1, 48);
    CHECK(rig.levelOf(1) > silent);
    rig.app.workspace.setDragging(false);
    rig.lift(1);
    rig.goTo(500);
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("with Rec. wipes, old notes on the row go from the first key on, and are not heard")
{
    for (const bool wipes : {false, true}) {
        CAPTURE(wipes);
        RecordingRig rig(8);
        rig.app.toggles.set(Toggle::recordingWipes, wipes);
        for (const int step : {0, 2, 5, 6})
            rig.put(0, step, oldNote);
        rig.put(0, 3, Stop{});
        rig.put(1, 5, oldNote);
        rig.play();
        rig.goTo(135);
        rig.touch(1, 48);
        rig.goTo(180);
        rig.lift(1); // For step 3.
        rig.goTo(630);
        CHECK((rig.levelOf(1) > silent) == !wipes); // The old note of step 6.
        CHECK(rig.levelOf(2) > silent);
        rig.goTo(980);
        CHECK(rig.steps() == (wipes ? "on-....." : "ono-.oo."));
        CHECK(rig.steps(2) == ".....o..");
        rig.goTo(1980);
        CHECK(rig.steps() == (wipes ? ".n-....." : "ono-.oo."));
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == rig.before);
    }
}

TEST_CASE("Rec. wipes goes on after a chord on all of its rows, and then the next key decides")
{
    RecordingRig rig(8);
    rig.app.toggles.set(Toggle::recordingWipes, true);
    for (const int track : {0, 1, 2, 3})
        for (int step = 0; step < 8; ++step)
            rig.put(track, step, oldNote);
    rig.play();
    rig.goTo(10);
    for (const int finger : {1, 2, 3})
        rig.touch(finger, 44 + 4 * finger);
    rig.goTo(110);
    for (const int finger : {1, 2, 3})
        rig.lift(finger);
    rig.goTo(280);
    for (const int track : {1, 2, 3})
        CHECK(rig.levelOf(track) <= silent);
    CHECK(rig.levelOf(4) > silent);
    rig.goTo(490); // Step 5 begins before it is known whether other keys come together with this one.
    rig.touch(1, 48);
    rig.goTo(610);
    rig.lift(1);
    rig.goTo(980);
    CHECK(rig.steps(1) == "n-..n-..");
    CHECK(rig.steps(2) == "n-..oooo");
    CHECK(rig.steps(3) == "n-..oooo");
    CHECK(rig.steps(4) == "oooooooo");
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("with Rec. wipes, a key that stays down keeps its row wiped when others change, and one that is up does not")
{
    RecordingRig rig(8);
    rig.app.toggles.set(Toggle::recordingWipes, true);
    for (const int track : {0, 1, 2, 3})
        for (const int step : {3, 5, 6})
            rig.put(track, step, oldNote);
    rig.play();
    rig.goTo(10);
    for (const int finger : {1, 2, 3})
        rig.touch(finger, 44 + 4 * finger);
    rig.goTo(240);
    rig.lift(3); // Its row belongs to the chord until the next key.
    rig.goTo(500);
    rig.touch(4, 53);
    rig.goTo(560);
    rig.lift(2);
    rig.goTo(860);
    rig.lift(4);
    rig.lift(1);
    rig.goTo(980);
    CHECK(rig.steps(1) == "n......-");
    CHECK(rig.steps(2) == "n...n..-");
    CHECK(rig.steps(3) == "n.-..oo.");
    CHECK(rig.steps(4) == "...o.oo.");
}

TEST_CASE("with Rec. wipes, an old note right after a key does not cut it off, however fast the song is")
{
    RecordingRig rig(8);
    rig.app.toggles.set(Toggle::recordingWipes, true);
    REQUIRE(rig.app.editor.apply(setTempo(Tempo{Tempo::highest})).ok()); // A step takes 54 ms, and a key waits longer.
    for (int step = 1; step < 6; ++step)
        rig.put(0, step, Stop{});
    rig.play();
    rig.goTo(5);
    rig.touch(1, 48);
    for (int block = 0; block < 25; ++block)
        CHECK(rig.levelOf(1) > silent);
    rig.lift(1); // At 255 ms, for step 6.
    rig.goTo(420);
    CHECK(rig.steps() == "n....-..");
}

TEST_CASE("with Arp on and Rec. wipes, a recorded arp note clears its own row from there on")
{
    ArpRecordingRig rig;
    rig.app.toggles.set(Toggle::recordingWipes, true);
    for (const int track : {0, 1})
        for (int step = 0; step < 8; ++step)
            rig.put(track, step, oldNote);
    rig.play();
    rig.goTo(260);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.goTo(510);
    rig.touch(3, 55);
    rig.goTo(740);
    for (const int finger : {1, 2, 3})
        rig.lift(finger); // For step 7.
    rig.goTo(890);
    CHECK(rig.levelOf(1) <= silent); // The old note of step 8.
    CHECK(rig.levelOf(2) > silent);
    rig.goTo(980);
    CHECK(rig.steps() == "oon.n.-.");
    CHECK(rig.keysAt(3) == std::vector{48, 52});
    CHECK(rig.keysAt(5) == std::vector{48, 52, 55});
    CHECK(rig.steps(2) == "oooooooo");
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("with Arp on and Rec. wipes, an old stop right after the keys does not cut the arp note off")
{
    ArpRecordingRig rig;
    rig.app.toggles.set(Toggle::recordingWipes, true);
    REQUIRE(rig.app.editor.apply(setTempo(Tempo{Tempo::highest})).ok()); // A step takes 54 ms, and a key waits longer.
    for (int step = 1; step < 7; ++step)
        rig.put(0, step, Stop{});
    rig.play();
    rig.goTo(5);
    rig.touch(1, 48);
    rig.touch(2, 52);
    for (int block = 0; block < 20; ++block)
        CHECK(rig.levelOf(1) > silent);
    rig.touch(3, 55); // At 205 ms, for step 5.
    for (int block = 0; block < 15; ++block) // So long that it cannot be the next note of a melody.
        CHECK(rig.levelOf(1) > silent);
    for (const int finger : {1, 2, 3})
        rig.lift(finger); // At 355 ms, for step 8.
    rig.goTo(420);
    CHECK(rig.steps() == "n...n..-");
    CHECK(rig.keysAt(1) == std::vector{48, 52});
    CHECK(rig.keysAt(5) == std::vector{48, 52, 55});
}

TEST_CASE("once the recording ends, no more old notes are wiped, also while something still waits for its step")
{
    for (const bool stopsSong : {false, true}) {
        CAPTURE(stopsSong);
        RecordingRig rig(8);
        rig.app.toggles.set(Toggle::recordingWipes, true);
        for (const int step : {4, 5, 6})
            rig.put(0, step, oldNote);
        rig.play();
        rig.goTo(330);
        rig.touch(1, 48);
        rig.goTo(340);
        rig.lift(1);
        if (stopsSong)
            rig.app.workspace.togglePlay();
        else
            rig.app.workspace.setRecordOn(false);
        rig.goTo(980);
        CHECK(rig.steps() == "...nooo.");
    }
}

TEST_CASE("a copy of a pattern can be placed and taken out again in one recording")
{
    RecordingRig rig;
    auto& workspace = rig.app.workspace;
    REQUIRE_FALSE(rig.app.editor.canUndo());
    rig.play();
    rig.goTo(10);
    const OrderSlot source{0, 0}, copy{1, 0};
    workspace.selectInOrder(0, 0);
    REQUIRE(workspace.change(copyPatternTo(source, copy, CopyOfPattern::withNewNumber)));
    workspace.selectRightClickCopy(copy, source);
    CHECK(workspace.takeOutCopy(removeFromColumn(copy)));
    CHECK(rig.app.editor.song().order == rig.before.order);
}

TEST_CASE("another song in view ends the recording, which is one undo step in its own song")
{
    RecordingRig rig;
    rig.play();
    rig.goTo(2 * stepMilliseconds + 10);
    rig.press(Keys::midi);
    rig.wait(10);
    SongAside other;
    const auto untouched = other.snapshot();
    rig.app.workspace.swapSong(other);
    CHECK_FALSE(rig.app.workspace.isRecordOn());
    rig.wait(3 * stepMilliseconds);
    rig.letGo(Keys::midi);
    rig.wait(3 * stepMilliseconds);
    CHECK(rig.app.workspace.isPlayingInBackground());
    CHECK_FALSE(rig.app.workspace.isRecording());
    CHECK(rig.app.editor.snapshot() == untouched);

    rig.app.workspace.swapSong(other);
    CHECK(rig.app.workspace.isPlaying());
    CHECK_FALSE(rig.app.workspace.isRecording());
    CHECK(std::ranges::count(rig.steps(), 'n') == 1);
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("a song that has come back from the background records on the steps where its keys are heard")
{
    RecordingRig rig(stepCount, false);
    rig.play();
    rig.goTo(2 * stepMilliseconds + 10);
    SongAside other;
    rig.app.workspace.swapSong(other);
    rig.wait(3 * stepMilliseconds);
    rig.app.workspace.swapSong(other);
    rig.app.workspace.setRecordOn(true);
    rig.goTo(7 * stepMilliseconds + 10);
    rig.press(Keys::midi);
    rig.wait(20);
    rig.letGo(Keys::midi);
    rig.wait(2 * stepMilliseconds);
    CHECK(rig.steps().find('n') == 7);
    CHECK(std::ranges::count(rig.steps(), 'n') == 1);
}

TEST_CASE("locked pads record equal pitches on kick and hat tracks with independent releases")
{
    RecordingRig rig(8);
    auto& workspace = rig.app.workspace;
    REQUIRE(workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
    for (const auto& preset : builtInPresets()) {
        if (preset.sound.name == "Kick")
            REQUIRE(workspace.change(replaceInstrument(InstrumentNumber{1}, preset.sound)));
        if (preset.sound.name == "Hat")
            REQUIRE(workspace.change(replaceInstrument(InstrumentNumber{16}, preset.sound)));
    }
    REQUIRE(rig.app.editor.song().instruments.front().name == "Kick");
    REQUIRE(rig.app.editor.song().instruments.back().name == "Hat");
    rig.cursorOn(7, 1);
    rig.play();
    rig.goTo(10);
    const auto kick = workspace.pressPad(PadNumber{1}, Pitch{60});
    const auto hat = workspace.pressPad(PadNumber{16}, Pitch{60});
    CHECK(rig.levelOf(1) > 0.0f);
    CHECK(rig.levelOf(16) > 0.0f);
    rig.goTo(125);
    workspace.letGo(kick);
    rig.goTo(375);
    workspace.letGo(hat);
    rig.goTo(600);
    CHECK(rig.steps(1) == "n-......");
    CHECK(rig.steps(16) == "n..-....");
    CHECK(rig.steps(7) == "........");
    REQUIRE(rig.noteAt(0, 0));
    REQUIRE(rig.noteAt(15, 0));
    CHECK(rig.noteAt(0, 0)->instrument == InstrumentNumber{1});
    CHECK(rig.noteAt(15, 0)->instrument == InstrumentNumber{16});
    CHECK(workspace.cursor().track == 6);
    CHECK(workspace.isWriting());
    CHECK_FALSE(workspace.hasHeldNoteOwners());
    workspace.togglePlay();
    workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

namespace {

struct PadRig : RecordingRig {
    PadRig() : RecordingRig(8)
    {
        for (const auto& preset : builtInPresets())
            if (preset.sound.name == "Kick" || preset.sound.name == "Hat") {
                REQUIRE(workspace.change(addInstrument(preset.sound)));
                const auto number = InstrumentNumber{static_cast<int>(app.editor.song().instruments.size())};
                const bool kick = preset.sound.name == "Kick";
                (kick ? kickNumber : hatNumber) = number;
                REQUIRE(workspace.change(assignPad(PadNumber{kick ? 1 : 16}, number)));
            }
        REQUIRE(kickNumber);
        REQUIRE(hatNumber);
        for (int i = 2; i < 16; ++i)
            REQUIRE(workspace.change(assignPad(PadNumber{i}, InstrumentNumber{1})));
        cursorOn(7, 1);
    }

    Press hitPad(int number) { return workspace.pressPad(PadNumber{number}, Pitch{60}); }

    Workspace& workspace = app.workspace;
    std::optional<InstrumentNumber> kickNumber, hatNumber;
};

} // namespace

TEST_CASE("pad chords replace only their cells, advance once and undo together")
{
    PadRig rig;
    auto& workspace = rig.workspace;
    rig.put(6, 0, Stop{});
    rig.put(7, 0, oldNote);
    rig.put(5, 0, oldNote);
    const auto before = rig.app.editor.song();
    const auto kick = rig.hitPad(1);
    const auto hat = rig.hitPad(16);
    workspace.letGo(kick);
    CHECK(rig.cursor() == "7:1");
    workspace.letGo(hat);
    CHECK(rig.cursor() == "7:2");
    REQUIRE(rig.noteAt(6, 0));
    REQUIRE(rig.noteAt(7, 0));
    CHECK(rig.noteAt(6, 0)->instrument == *rig.kickNumber);
    CHECK(rig.noteAt(7, 0)->instrument == *rig.hatNumber);
    CHECK(rig.at(5, 0) == Slot{oldNote});
    workspace.undo();
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("pad chords wrap from track 16 to 13 and refuse a fifth hit")
{
    PadRig rig;
    rig.cursorOn(16, 1);
    std::array<Press, 4> hits{};
    for (int i = 0; i < 4; ++i) {
        auto& hit = hits.at(static_cast<std::size_t>(i));
        hit = rig.hitPad(i + 1);
        REQUIRE(hit != Press::none);
    }
    CHECK(rig.hitPad(16) == Press::none);
    for (auto press : hits)
        rig.workspace.letGo(press);
    for (int track = 12; track < 16; ++track)
        REQUIRE(rig.noteAt(track, 0));
    CHECK(rig.noteAt(15, 0)->instrument == *rig.kickNumber);
    CHECK_FALSE(rig.noteAt(0, 0));
    CHECK(rig.cursor() == "16:2");
}

TEST_CASE("pad chords on distant locked tracks advance only the selected track once")
{
    PadRig rig;
    REQUIRE(rig.workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
    const auto kick = rig.hitPad(1);
    const auto hat = rig.hitPad(16);
    rig.workspace.letGo(hat);
    CHECK(rig.cursor() == "7:1");
    rig.workspace.letGo(kick);
    CHECK(rig.cursor() == "7:2");
    REQUIRE(rig.noteAt(0, 0));
    REQUIRE(rig.noteAt(15, 0));
    CHECK(rig.noteAt(15, 0)->instrument == InstrumentNumber{16});
    CHECK(rig.workspace.isWriting());
}

TEST_CASE("pad chords with Write off sound on separate tracks without advancing")
{
    PadRig rig;
    rig.workspace.setWriting(false);
    const auto before = rig.app.editor.snapshot();
    const auto kick = rig.hitPad(1);
    const auto hat = rig.hitPad(16);
    CHECK(rig.levelOf(7) > 0.0f);
    CHECK(rig.levelOf(8) > 0.0f);
    rig.workspace.letGo(kick);
    rig.workspace.letGo(hat);
    CHECK_FALSE(rig.workspace.isWriting());
    CHECK(rig.app.editor.snapshot() == before);
    CHECK(rig.cursor() == "7:1");
}

TEST_CASE("pad chords record on one step across the midpoint and keep each assigned sound")
{
    PadRig rig;
    rig.play();
    rig.goTo(55);
    const auto kick = rig.hitPad(1);
    rig.goTo(70);
    const auto hat = rig.hitPad(16);
    rig.goTo(125);
    rig.workspace.letGo(hat);
    rig.goTo(250);
    rig.workspace.letGo(kick);
    rig.goTo(500);
    CHECK(rig.steps(7) == "n.-.....");
    CHECK(rig.steps(8) == "n-......");
    REQUIRE(rig.noteAt(6, 0));
    REQUIRE(rig.noteAt(7, 0));
    CHECK(rig.noteAt(6, 0)->instrument == *rig.kickNumber);
    CHECK(rig.noteAt(7, 0)->instrument == *rig.hatNumber);
    CHECK(rig.workspace.cursor().track == 6);
}

TEST_CASE("a third recorded pad keeps the released kick on the same step")
{
    PadRig rig;
    rig.play();
    rig.goTo(40);
    const auto kick = rig.hitPad(1);
    rig.goTo(50);
    const auto second = rig.hitPad(2);
    rig.goTo(60);
    rig.workspace.letGo(kick);
    rig.goTo(70);
    const auto hat = rig.hitPad(16);
    rig.goTo(125);
    rig.workspace.letGo(hat);
    rig.workspace.letGo(second);
    rig.goTo(500);

    REQUIRE(rig.noteAt(6, 0));
    CHECK(rig.noteAt(6, 0)->instrument == *rig.kickNumber);
    REQUIRE(rig.noteAt(7, 0));
    CHECK(rig.noteAt(7, 0)->instrument == InstrumentNumber{1});
    REQUIRE(rig.noteAt(4, 0));
    CHECK(rig.noteAt(4, 0)->instrument == *rig.hatNumber);
}

TEST_CASE("after one of four equal-pitch pads goes up the next hit begins another chord")
{
    PadRig rig;
    const auto first = rig.hitPad(1);
    const auto second = rig.hitPad(2);
    const auto third = rig.hitPad(3);
    const auto fourth = rig.hitPad(4);
    rig.workspace.letGo(first);
    const auto hat = rig.hitPad(16);
    REQUIRE(hat != Press::none);
    REQUIRE(rig.noteAt(6, 1));
    CHECK(rig.noteAt(6, 1)->instrument == *rig.hatNumber);
    for (const auto hit : {second, third, fourth})
        rig.workspace.letGo(hit);
    CHECK(rig.cursor() == "7:2");
    rig.workspace.letGo(hat);
    CHECK(rig.cursor() == "7:3");
}

TEST_CASE("Stop follows the pad that replaced the second hit of a full chord")
{
    PadRig rig;
    const auto first = rig.hitPad(1);
    const auto second = rig.hitPad(2);
    const auto third = rig.hitPad(3);
    const auto fourth = rig.hitPad(4);
    rig.workspace.letGo(second);
    const auto hat = rig.hitPad(16);
    REQUIRE(rig.noteAt(7, 1));
    CHECK(rig.noteAt(7, 1)->instrument == *rig.hatNumber);
    for (const auto press : {first, third, fourth, hat})
        rig.workspace.letGo(press);
    rig.workspace.enterStop();
    CHECK(rig.at(7, 2) == Slot{Stop{}});
}

TEST_CASE("Rec Snap rounds live notes on long and short shuffled steps")
{
    struct Hit {
        RecSnap snap;
        int milliseconds, step, parts;
    };
    // With 80% shuffle the first four steps start at 0, 175, 250 and 425 ms.
    for (const auto hit : {Hit{RecSnap::four, 249, 0, 0}, Hit{RecSnap::four, 250, 4, 0},
                           Hit{RecSnap::three, 212, 0, 0}, Hit{RecSnap::three, 213, 3, 0},
                           Hit{RecSnap::two, 124, 0, 0}, Hit{RecSnap::two, 125, 2, 0},
                           Hit{RecSnap::one, 88, 1, 0}, Hit{RecSnap::half, 86, 0, 12},
                           Hit{RecSnap::third, 58, 0, 8}, Hit{RecSnap::third, 225, 1, 16},
                           Hit{RecSnap::quarter, 231, 1, 18}, Hit{RecSnap::eighth, 164, 0, 21},
                           Hit{RecSnap::eighth, 165, 1, 0}, Hit{RecSnap::eighth, 185, 1, 3}}) {
        CAPTURE(hit.milliseconds);
        RecordingRig rig;
        REQUIRE(rig.app.workspace.change(setShuffle(Shuffle{80})));
        CHECK(rig.app.workspace.recSnap() == RecSnap::one);
        rig.app.workspace.setRecSnap(hit.snap);
        rig.play();
        rig.goTo(hit.milliseconds);
        rig.touch(1, 48);
        rig.wait(10);
        rig.lift(1);
        rig.goTo(800);
        const auto* note = rig.noteAt(0, hit.step);
        REQUIRE(note);
        CHECK(note->offset.parts() == hit.parts);
    }
}

TEST_CASE("Rec Snap keeps a pad chord on one subdivision and carries to the next pass")
{
    PadRig rig;
    rig.workspace.setRecSnap(RecSnap::quarter);
    rig.play();
    rig.goTo(32);
    const auto kick = rig.hitPad(1);
    rig.goTo(70);
    const auto hat = rig.hitPad(16);
    rig.goTo(200);
    rig.workspace.letGo(hat);
    rig.workspace.letGo(kick);
    rig.goTo(400);
    REQUIRE(rig.noteAt(6, 0));
    REQUIRE(rig.noteAt(7, 0));
    CHECK(rig.noteAt(6, 0)->offset == NoteOffset{6});
    CHECK(rig.noteAt(7, 0)->offset == NoteOffset{6});
    rig.goTo(990);
    const auto again = rig.hitPad(1);
    rig.goTo(1050);
    rig.workspace.letGo(again);
    rig.goTo(1200);
    REQUIRE(rig.noteAt(6, 0));
    CHECK(rig.noteAt(6, 0)->offset == NoteOffset{});
    CHECK_FALSE(rig.noteAt(6, 7));
}

TEST_CASE("Rec Snap clears the earlier delay when a live note meets a neighbour")
{
    for (const int neighbour : {0, 2}) {
        CAPTURE(neighbour);
        RecordingRig rig;
        rig.put(0, neighbour, Note{.offset = NoteOffset{12}});
        rig.app.workspace.setRecSnap(RecSnap::half);
        rig.play();
        rig.goTo(185);
        rig.touch(1, 48);
        rig.goTo(250);
        rig.lift(1);
        rig.goTo(400);
        REQUIRE(rig.noteAt(0, neighbour));
        REQUIRE(rig.noteAt(0, 1));
        CHECK(rig.noteAt(0, std::min(neighbour, 1))->offset == NoteOffset{});
        CHECK(rig.noteAt(0, std::max(neighbour, 1))->offset == NoteOffset{12});
    }
}
