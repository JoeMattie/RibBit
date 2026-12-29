#include "MidiRig.h"

#include <algorithm>
#include <map>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct Played {
    int milliseconds;
    juce::MidiMessage message;
};

/// All of them arrive together, as after a moment in which the screen was busy. Each says when it was played.
void sendAtOnce(MidiRig& rig, std::vector<Played> played)
{
    std::ranges::sort(played, {}, &Played::milliseconds);
    constexpr double nowInSeconds = 10;
    rig.app.midi.clock = [] { return nowInSeconds; }; // Or a pause here makes the first keys too old to count.
    for (auto& [milliseconds, message] : played) {
        message.setTimeStamp(nowInSeconds - 0.8 + milliseconds * 0.001);
        rig.midi.sendOnly("Keyboard A", message);
    }
    deliverMessages();
}

} // namespace

TEST_CASE("held MIDI keys write the same song as fingers on the screen, in every order")
{
    // On the Keytar, each white key is one semitone, so B-1 is the 11th after the one with number 48.
    const std::map<int, int> numbersOnKeytar{{48, 48}, {52, 55}, {55, 60}, {59, 67}};
    for (const bool withTwoRows : {false, true})
        for (const bool withAutoStep : {false, true}) {
            CAPTURE(withTwoRows);
            CAPTURE(withAutoStep);
            MidiRig byMidi(withAutoStep, withTwoRows);
            MidiRig byFingers(withAutoStep, withTwoRows);
            const auto numberOf = [&](int pitch) { return withTwoRows ? numbersOnKeytar.at(pitch) : pitch; };
            std::vector<int> down{48, 52, 55, 59};
            do {
                std::vector<int> up = down;
                std::ranges::rotate(up, up.begin() + 1);
                for (const int pitch : down) {
                    byMidi.hit(numberOf(pitch), Velocity::highest);
                    byFingers.touch(pitch, pitch);
                    CHECK(byMidi.app.editor.song() == byFingers.app.editor.song());
                }
                CHECK(byMidi.slotsOn(byMidi.app.workspace.cursor().step + 1) == "C-1 E-1 G-1 B-1");
                for (const int pitch : up) {
                    byMidi.letGoOfKey(numberOf(pitch));
                    byFingers.lift(pitch);
                    CHECK(byMidi.cursor() == byFingers.cursor());
                }
            } while (std::ranges::next_permutation(down).found);
            CHECK(byMidi.undoAll() == byFingers.undoAll());
        }
}

TEST_CASE("each note of a chord keeps the velocity of its own hit, whichever came first")
{
    MidiRig rig;
    rig.hit(55, 30);
    rig.hit(48, 110);
    rig.hit(52, 70);
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.noteAt(0, 0)->velocity == Velocity(110));
    CHECK(rig.noteAt(1, 0)->velocity == Velocity(70));
    CHECK(rig.noteAt(2, 0)->velocity == Velocity(30));
    CHECK(rig.app.workspace.velocity() == Velocity(127));
    for (const int number : {48, 52, 55})
        rig.letGoOfKey(number);
    CHECK(rig.app.workspace.velocity() == Velocity(127));
    CHECK(rig.undoAll() == 1);
    CHECK(rig.notesWritten() == 0);
}

TEST_CASE("the velocity slider follows a MIDI key only when the cursor stays on its note")
{
    MidiRig rig(false);
    auto& workspace = rig.app.workspace;
    workspace.setVelocity(Velocity(64));
    rig.hit(52, 90);
    CHECK(workspace.velocity() == Velocity(90));
    rig.hit(55, 20); // Lies on the next track, and the cursor stays on E-1.
    CHECK(workspace.velocity() == Velocity(90));
    rig.hit(48, 40); // Lies under the cursor from now on.
    CHECK(workspace.velocity() == Velocity(40));
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    for (const int number : {48, 52, 55})
        rig.letGoOfKey(number);
    CHECK(workspace.velocity() == Velocity(40));

    workspace.setWriting(false);
    rig.hit(48, 99);
    CHECK(workspace.velocity() == Velocity(40));
}

TEST_CASE("a finger on the screen and a MIDI key write one chord, each with its own velocity")
{
    MidiRig rig;
    rig.app.workspace.setVelocity(Velocity(64));
    rig.touch(1, 55);
    rig.hit(48, 100);
    CHECK(rig.slotsOn(1) == "C-1 G-1 - -");
    CHECK(rig.noteAt(0, 0)->velocity == Velocity(100));
    CHECK(rig.noteAt(1, 0)->velocity == Velocity(64));
    rig.lift(1);
    CHECK(rig.cursor() == "1:1");
    rig.letGoOfKey(48);
    CHECK(rig.cursor() == "1:2");
}

TEST_CASE("a fifth MIDI key is silent and writes nothing until it is hit again")
{
    MidiRig rig;
    for (const int number : {48, 52, 55, 59, 62})
        rig.hit(number);
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 B-1");
    CHECK(rig.tracksHeard() == "1 2 3 4");
    CHECK(rig.keysDown() == "C-1 E-1 G-1 B-1");
    for (const int number : {48, 52, 55, 59})
        rig.letGoOfKey(number);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.cursor() == "1:2");
    rig.letGoOfKey(62);
    rig.hit(62);
    CHECK(rig.slotsOn(2) == "D-2 - - -");
}

TEST_CASE("the time at which MIDI keys were hit tells a melody from a chord, also when all of it arrives at once")
{
    MidiRig melody;
    sendAtOnce(melody, {{0, keyDown(48, 50)},
                        {200, keyDown(52, 60)},
                        {240, keyUp(48)},
                        {400, keyDown(50, 70)},
                        {480, keyUp(52)},
                        {600, keyUp(50)}});
    CHECK(melody.slotsOn(1) == "C-1 - - -");
    CHECK(melody.slotsOn(2) == "E-1 - - -");
    CHECK(melody.slotsOn(3) == "D-1 - - -");
    CHECK(melody.noteAt(0, 1)->velocity == Velocity(60));
    CHECK(melody.cursor() == "1:4");
    CHECK(melody.undoAll() == 3);

    MidiRig added;
    sendAtOnce(added, {{0, keyDown(48)}, {200, keyDown(52)}, {400, keyUp(48)}, {500, keyUp(52)}});
    CHECK(added.slotsOn(1) == "C-1 E-1 - -");
    CHECK(added.undoAll() == 1);
}

TEST_CASE("a melody after the millisecond clock wraps stays a melody when the screen was busy")
{
    MidiRig rig;
    constexpr double wrapSeconds = 4294967296.0 / 1000.0;
    rig.app.midi.clock = [] { return wrapSeconds + 1.0; };
    rig.midi.sendOnly("Keyboard A", keyDown(48, 50).withTimeStamp(0.100));
    rig.midi.sendOnly("Keyboard A", keyDown(52, 60).withTimeStamp(0.300));
    rig.midi.sendOnly("Keyboard A", keyUp(48).withTimeStamp(0.340));
    rig.midi.sendOnly("Keyboard A", keyUp(52).withTimeStamp(0.700));
    deliverMessages();
    REQUIRE(rig.slotsOn(1) == "C-1 - - -");
    REQUIRE(rig.slotsOn(2) == "E-1 - - -");
    CHECK(rig.noteAt(0, 1)->velocity == Velocity(60));
    CHECK(rig.cursor() == "1:3");
    CHECK(rig.undoAll() == 2);
}

TEST_CASE("All notes off and unplugging end a chord as it is, also with a key that has just come")
{
    for (const bool isUnplugged : {false, true}) {
        CAPTURE(isUnplugged);
        MidiRig rig;
        rig.hit(48);
        rig.clock += std::chrono::milliseconds{500};
        rig.hit(52);
        CHECK(rig.slotsOn(1) == "C-1 - - -");
        if (isUnplugged)
            rig.midi.unplug("Keyboard A");
        else
            rig.midi.send("Keyboard A", juce::MidiMessage::allNotesOff(1));
        CHECK(rig.slotsOn(1) == "C-1 E-1 - -");
        CHECK(rig.tracksHeard() == "");
        CHECK(rig.cursor() == "1:2");
        CHECK(rig.undoAll() == 1);
    }
}

TEST_CASE("All notes off and unplugging decide nothing about other keys when that keyboard holds none")
{
    for (const auto& [played, other] : {std::pair{"Keyboard A", "Keyboard B"}, std::pair{"Keyboard B", "Keyboard A"}})
        for (const bool isUnplugged : {false, true}) {
            CAPTURE(played);
            CAPTURE(isUnplugged);
            MidiRig rig;
            rig.midi.send(played, keyDown(48));
            rig.clock += std::chrono::milliseconds{500};
            rig.midi.send(played, keyDown(52));
            if (isUnplugged)
                rig.midi.unplug(other);
            else
                rig.midi.send(other, juce::MidiMessage::allNotesOff(1));
            rig.clock += std::chrono::milliseconds{80};
            rig.midi.send(played, keyUp(48));
            rig.midi.send(played, keyUp(52));
            CHECK(rig.slotsOn(1) == "C-1 - - -");
            CHECK(rig.slotsOn(2) == "E-1 - - -");
            CHECK(rig.undoAll() == 2);
        }
}
