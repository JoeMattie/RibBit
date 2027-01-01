#include "WritingRig.h"

#include "core/edit/EffectGoalCommands.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SongCommands.h"
#include "songfile/format/SongText.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// The pitches as slotsOn() shows them when the cursor is on the first track.
juce::String inOrder(std::vector<int> pitches)
{
    std::ranges::sort(pitches);
    juce::StringArray slots;
    for (int track = 0; track < tracksInPattern; ++track)
        slots.add(track < static_cast<int>(pitches.size())
                      ? piano::nameOf(Pitch(pitches[static_cast<std::size_t>(track)]))
                      : juce::String("-"));
    return slots.joinIntoString(" ");
}

std::vector<int> firstFingers(int count)
{
    std::vector<int> fingers(static_cast<std::size_t>(count));
    std::iota(fingers.begin(), fingers.end(), 1);
    return fingers;
}

std::string textOf(const std::vector<int>& fingers)
{
    std::string text;
    for (const int finger : fingers)
        text += std::to_string(finger);
    return text;
}

/// Plays one chord on the first step of an empty song, checks each moment of it, and takes it back.
void playAndUndo(WritingRig& rig, const std::vector<int>& down, const std::vector<int>& up, bool byLetters)
{
    CAPTURE(textOf(down));
    CAPTURE(textOf(up));
    CAPTURE(byLetters);
    const bool hasAutoStep = rig.app.toggles.isOn(Toggle::moveCursorAfterNote);
    const auto letterOf = [&](int finger) { return (rig.hasTwoRows() ? "ADGJL" : "ZCBM.")[finger - 1]; };
    const auto pitchOf = [&](int finger) {
        if (!byLetters)
            return chord.at(static_cast<std::size_t>(finger - 1));
        constexpr std::array onPiano{48, 52, 55, 59, 62};
        constexpr std::array onTwoRows{52, 54, 56, 58, 60}; // The top row, so a tone apart.
        return (rig.hasTwoRows() ? onTwoRows : onPiano).at(static_cast<std::size_t>(finger - 1));
    };
    rig.cursorOn(1, 1);
    const Song before = rig.app.editor.song();

    std::vector<int> written;
    std::vector<int> writing; // Fingers. A fifth one is silent.
    for (const int finger : down) {
        byLetters ? rig.press(letterOf(finger)) : rig.touch(finger, pitchOf(finger));
        if (written.size() < tracksInPattern) {
            written.push_back(pitchOf(finger));
            writing.push_back(finger);
        }
        CHECK(rig.slotsOn(1) == inOrder(written));
        CHECK(rig.cursor() == "1:1");
    }
    for (const int finger : up) {
        byLetters ? rig.letGoOf(letterOf(finger)) : rig.lift(finger);
        std::erase(writing, finger);
        CHECK(rig.slotsOn(1) == inOrder(written));
        CHECK(rig.cursor() == (writing.empty() && hasAutoStep ? "1:2" : "1:1"));
    }
    CHECK(rig.slotsOn(2) == "- - - -");

    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.app.workspace.redo();
    CHECK(rig.slotsOn(1) == inOrder(written));
    rig.app.workspace.undo();
}

} // namespace

TEST_CASE("1 to 4 keys held together are written by pitch on one step, in every order of pressing and letting go")
{
    for (const bool hasTwoRows : {true, false})
        for (const bool hasAutoStep : {true, false}) {
            CAPTURE(hasTwoRows);
            CAPTURE(hasAutoStep);
            WritingRig rig(hasAutoStep, hasTwoRows);
            for (int count = 1; count <= 4; ++count) {
                auto down = firstFingers(count);
                do {
                    auto up = firstFingers(count);
                    do
                        playAndUndo(rig, down, up, false);
                    while (std::next_permutation(up.begin(), up.end()));
                } while (std::next_permutation(down.begin(), down.end()));
            }
        }
}

TEST_CASE("of 5 keys, the last one writes nothing, in every order")
{
    const auto fingers = firstFingers(5);
    WritingRig rig;
    auto order = fingers;
    do {
        playAndUndo(rig, order, fingers, false);
        playAndUndo(rig, fingers, order, false);
    } while (std::next_permutation(order.begin(), order.end()));
}

TEST_CASE("letters write chords as fingers do")
{
    for (const bool hasTwoRows : {true, false}) {
        CAPTURE(hasTwoRows);
        WritingRig rig(true, hasTwoRows);
        for (int count = 1; count <= 5; ++count) {
            const auto fingers = firstFingers(count);
            auto order = fingers;
            for (int turn = 0; turn < count; ++turn) {
                playAndUndo(rig, order, fingers, true);
                playAndUndo(rig, fingers, order, true);
                std::rotate(order.begin(), order.begin() + 1, order.end());
            }
        }
    }
}

TEST_CASE("Z, A and F on the two rows put C, E and G on three tracks, and Auto step goes on once")
{
    WritingRig rig;
    for (const char letter : {'A', 'F', 'Z'})
        rig.press(letter);
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.tracksHeard() == "1 2 3");
    CHECK(rig.keysDown() == "C-1 E-1 G-1");
    for (const char letter : {'A', 'F', 'Z'})
        rig.letGoOf(letter);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.cursor() == "1:2");
    CHECK(rig.undoAll() == 1);
    CHECK(rig.notesWritten() == 0);
}

TEST_CASE("from every track of every row, a chord goes round the 4 tracks of its row, on the first and the last step")
{
    for (int track = 1; track <= trackCount; ++track)
        for (const int step : {1, 32})
            for (const int count : {1, 2, 3, 4, 5}) {
                CAPTURE(track);
                CAPTURE(step);
                CAPTURE(count);
                WritingRig rig;
                Song before = songWithFourPatterns();
                for (int row = 1; row < rowCount; row += 2) // Two rows without a pattern. The chord brings one.
                    before.order.at(0).at(row).reset();
                REQUIRE(rig.app.workspace.openSong(before).ok());
                rig.cursorOn(track, step);
                for (int finger = count; finger >= 1; --finger) // From the highest down. The fifth is the lowest here.
                    rig.touch(finger, chord.at(static_cast<std::size_t>(finger - 1)));
                const int row = (track - 1) / tracksInPattern + 1;
                const int cursorInRow = (track - 1) % tracksInPattern;
                std::array<juce::String, tracksInPattern> expected{"-", "-", "-", "-"};
                for (int note = 0; note < std::min(count, 4); ++note)
                    expected.at(static_cast<std::size_t>((cursorInRow + note) % tracksInPattern)) =
                        piano::nameOf(Pitch(chord.at(static_cast<std::size_t>(note + (count == 5 ? 1 : 0)))));
                CHECK(rig.slotsOn(step, row)
                      == expected[0] + " " + expected[1] + " " + expected[2] + " " + expected[3]);
                CHECK(rig.notesWritten() == std::min(count, 4));
                rig.letGoOfFingers(count);
                CHECK(rig.cursor() == std::to_string(track) + ":" + (step == 32 ? "1" : "2"));
                rig.app.workspace.undo(); // Also the pattern that the chord made in a row without one.
                CHECK(rig.app.editor.song() == before);
                CHECK_FALSE(rig.app.editor.canUndo());
            }
}

TEST_CASE("a chord replaces a note, a stop, a glide or an END on its tracks, and one Undo brings all of it back")
{
    const Slot glide = Note{.pitch = Pitch(72), .velocity = Velocity(20), .glide = true};
    const std::vector<std::pair<Slot, juce::String>> kinds{
        {Note{.pitch = Pitch(74)}, "D-3"}, {Stop{}, "stop"}, {glide, "C-3~"}, {PatternBreak{}, "END"}, {Empty{}, "-"}};
    for (std::size_t first = 0; first < kinds.size(); ++first)
        for (const int count : {1, 2, 3, 4}) {
            CAPTURE(first);
            CAPTURE(count);
            WritingRig rig;
            juce::StringArray expected;
            for (int track = 0; track < tracksInPattern; ++track) {
                const auto& [slot, text] = kinds.at((first + static_cast<std::size_t>(track)) % kinds.size());
                rig.put(track, 4, slot);
                rig.put(track, 6, glide); // Later on the track, so it stays and bends the new note.
                expected.add(track < count ? piano::nameOf(Pitch(chord.at(static_cast<std::size_t>(track)))) : text);
            }
            const Song before = rig.app.editor.song();
            rig.cursorOn(1, 5);
            for (int finger = count; finger >= 1; --finger)
                rig.touch(finger, chord.at(static_cast<std::size_t>(finger - 1)));
            CHECK(rig.slotsOn(5) == expected.joinIntoString(" "));
            CHECK(rig.slotsOn(7) == "C-3~ C-3~ C-3~ C-3~");
            rig.letGoOfFingers(count);
            rig.app.workspace.undo();
            CHECK(rig.app.editor.song() == before);
        }
}

TEST_CASE("held keys sound together while they are written, each on its track, and a fifth is silent and stays up")
{
    for (const bool hasTwoRows : {true, false}) {
        CAPTURE(hasTwoRows);
        WritingRig rig(true, hasTwoRows);
        Ear ear(rig.app.workspace);
        rig.touch(1, 55); // The highest first. Its note moves in the grid, and its sound stays where it is.
        CHECK(rig.tracksHeard() == "1");
        rig.touch(2, 52);
        rig.touch(3, 48);
        CHECK(rig.tracksHeard() == "1 2 3");
        rig.touch(4, 59);
        rig.touch(5, 62);
        CHECK(rig.tracksHeard() == "1 2 3 4");
        CHECK(rig.keysDown() == "C-1 E-1 G-1 B-1");

        rig.lift(2);
        CHECK(rig.tracksHeard() == "1 3 4");
        CHECK(rig.keysDown() == "C-1 G-1 B-1");
        rig.lift(1);
        CHECK(rig.tracksHeard() == "3 4");
        rig.letGoOfFingers(5);
        CHECK(rig.tracksHeard() == "");
        CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 B-1");
        CHECK(rig.notesWritten() == 4);
        CHECK(rig.cursor() == "1:2");
        CHECK(ear.message.isEmpty());
    }
}

TEST_CASE("a key that joins while another one is still down writes on the same step, also after others went up")
{
    WritingRig rig;
    rig.touch(1, 52);
    rig.touch(2, 48);
    rig.lift(1);
    rig.touch(3, 55);
    rig.lift(2);
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.cursor() == "1:1");
    rig.lift(3);
    CHECK(rig.cursor() == "1:2");
    rig.touch(1, 50);
    rig.lift(1);
    CHECK(rig.slotsOn(2) == "D-1 - - -");
    CHECK(rig.cursor() == "1:3");
    CHECK(rig.undoAll() == 2);
}

TEST_CASE("a finger that slides alone writes each key on its own step, and one that slides in a chord changes its note")
{
    WritingRig rig;
    for (const int pitch : {48, 50, 52})
        rig.touch(1, pitch);
    CHECK(rig.slotsOn(1) == "C-1 - - -");
    CHECK(rig.slotsOn(2) == "D-1 - - -");
    CHECK(rig.slotsOn(3) == "E-1 - - -");
    CHECK(rig.cursor() == "1:3");

    rig.touch(2, 55);
    for (const int pitch : {56, 57, 47}) {
        rig.touch(2, pitch);
        CHECK(rig.tracksHeard() == "1 2");
    }
    CHECK(rig.slotsOn(3) == "B-0 E-1 - -");
    CHECK(rig.cursor() == "1:3");
    rig.lift(1);
    rig.touch(2, 60); // Alone again.
    CHECK(rig.slotsOn(3) == "B-0 E-1 - -");
    CHECK(rig.slotsOn(4) == "C-2 - - -");
    rig.lift(2);
    CHECK(rig.cursor() == "1:5");
    CHECK(rig.undoAll() == 4);
    CHECK(rig.notesWritten() == 0);
}

TEST_CASE("without Auto step, a finger that slides alone leaves its last key, and each key is a step for Undo")
{
    WritingRig rig(false);
    for (const int pitch : {48, 50, 52})
        rig.touch(1, pitch);
    rig.lift(1);
    CHECK(rig.slotsOn(1) == "E-1 - - -");
    CHECK(rig.cursor() == "1:1");
    rig.app.workspace.undo();
    CHECK(rig.slotsOn(1) == "D-1 - - -");
}

TEST_CASE("a pitch that is in the chord is not written twice, and a finger that leaves its key puts back what was there")
{
    WritingRig rig;
    const InstrumentNumber missing{9}; // From a song whose instrument was taken out.
    const auto putBefore = [&rig](int track, const Slot& slot) {
        Song song = rig.app.editor.song();
        song.findPattern(*song.order.at(0).at(0))->at({track, 0}) = slot;
        REQUIRE(rig.app.workspace.openSong(song).ok());
    };
    putBefore(1, Stop{});
    putBefore(2, Note{.pitch = Pitch(72), .instrument = missing});
    const Song before = rig.app.editor.song();
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.touch(3, 53);
    CHECK(rig.slotsOn(1) == "C-1 E-1 F-1 -");
    rig.mouseOn(48); // Now two keys hold this pitch.
    CHECK(rig.slotsOn(1) == "C-1 E-1 F-1 -");
    CHECK(rig.tracksHeard() == "1 2 3");

    rig.touch(2, 53); // Slides onto a pitch that is held already.
    CHECK(rig.slotsOn(1) == "C-1 F-1 C-3 -");
    CHECK(std::get<Note>(rig.at(2, 0)).instrument == missing);
    CHECK(rig.tracksHeard() == "1 3");
    rig.lift(1);
    rig.mouseOn(50); // Leaves a pitch that nobody holds any more. So this one takes its place.
    CHECK(rig.slotsOn(1) == "D-1 F-1 C-3 -");
    rig.touch(1, 48);
    CHECK(rig.slotsOn(1) == "C-1 D-1 F-1 -");
    rig.letGoOfFingers(3);
    CHECK(rig.cursor() == "1:1");
    rig.mouseUp();
    CHECK(rig.cursor() == "1:2");
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.undoAll() == 1);
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("a finger that slides onto another key of the chord leaves no slot full that was empty")
{
    WritingRig rig;
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.touch(3, 55);
    REQUIRE(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    rig.touch(2, 55);
    CHECK(rig.slotsOn(1) == "C-1 G-1 - -");
    rig.letGoOfFingers(3);
    CHECK(rig.slotsOn(1) == "C-1 G-1 - -");
    CHECK(rig.undoAll() == 1);
}

TEST_CASE("when two keys hold one pitch and one of them slides on, the pitch stays, and a full chord has no room")
{
    WritingRig rig;
    rig.touch(1, 48);
    rig.mouseOn(48);
    rig.mouseOn(50);
    CHECK(rig.slotsOn(1) == "C-1 D-1 - -");
    rig.touch(3, 55);
    rig.touch(4, 59);
    rig.touch(5, 59);
    rig.touch(5, 62);
    CHECK(rig.slotsOn(1) == "C-1 D-1 G-1 B-1");
    CHECK(rig.keysDown() == "C-1 D-1 G-1 B-1");
    rig.touch(5, 64); // It stays silent until it goes up.
    CHECK(rig.slotsOn(1) == "C-1 D-1 G-1 B-1");
    rig.letGoOfFingers(5);
    rig.mouseUp();
    CHECK(rig.cursor() == "1:2");
    CHECK(rig.tracksHeard() == "");
}

TEST_CASE("each note of a chord has the instrument and the velocity that are set when its key goes down")
{
    WritingRig rig(false);
    REQUIRE(rig.app.workspace.change(addInstrument({.name = "Second"})));
    auto& workspace = rig.app.workspace;
    workspace.tapSlot({0, 9}); // Moving the slider changes the note at the cursor, so choose both beforehand.
    workspace.setVelocity(Velocity(40));
    workspace.tapSlot({0, 0});
    rig.touch(1, 55);
    workspace.setInstrument(InstrumentNumber(2));
    rig.touch(2, 48);
    CHECK(rig.slotsOn(1) == "C-1 G-1 - -");
    CHECK(rig.noteAt(0, 0)->instrument == InstrumentNumber(2));
    CHECK(rig.noteAt(1, 0)->instrument == InstrumentNumber(1));
    CHECK(rig.noteAt(0, 0)->velocity == Velocity(40));
    CHECK(rig.noteAt(1, 0)->velocity == Velocity(40));
    rig.mouseOn(55); // Again, now with the other sound. The last press counts, as in any slot.
    CHECK(rig.slotsOn(1) == "C-1 G-1 - -");
    CHECK(rig.noteAt(1, 0)->instrument == InstrumentNumber(2));
}

TEST_CASE("a chord takes over the velocities that the slider sets, and keeps them when more keys join it")
{
    for (const bool hasAutoStep : {true, false}) {
        CAPTURE(hasAutoStep);
        WritingRig rig(hasAutoStep);
        auto& workspace = rig.app.workspace;
        const auto velocities = [&rig] {
            std::vector<int> all;
            for (int track = 0; track < tracksInPattern; ++track)
                if (const auto* note = rig.noteAt(track, 0))
                    all.push_back(note->velocity.value());
            return all;
        };
        rig.touch(1, 52);
        workspace.setVelocity(Velocity(60));
        CHECK(velocities() == std::vector{60});
        rig.touch(2, 48); // Lower, so it lies under the cursor from now on.
        workspace.setVelocity(Velocity(30));
        CHECK(velocities() == std::vector{30, 60});
        rig.touch(3, 55);
        CHECK(velocities() == std::vector{30, 60, 30});
        rig.lift(1);
        workspace.setVelocity(Velocity(20));
        CHECK(velocities() == std::vector{20, 60, 30});
        rig.touch(1, 52); // Again, so it counts as a new note.
        rig.touch(4, 57);
        CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 A-1");
        CHECK(velocities() == std::vector{20, 20, 30, 20});
        rig.letGoOfFingers(4);
        CHECK(rig.cursor() == (hasAutoStep ? "1:2" : "1:1"));
        CHECK(rig.undoAll() == 7);
        CHECK(rig.notesWritten() == 0);
    }
}

TEST_CASE("with Vel. to all, a chord takes over the velocities of all its notes and of the notes beside it")
{
    WritingRig rig;
    rig.put(2, 0, noteWith(72, 11));
    rig.put(3, 0, noteWith(74, 12));
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    rig.app.workspace.select(SlotRect::spanning({0, 0}, {3, 0}));
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.app.workspace.setVelocity(Velocity(40));
    rig.touch(3, 55);
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 D-3");
    for (int track = 0; track < tracksInPattern; ++track)
        CHECK(rig.noteAt(track, 0)->velocity == Velocity(40));
    rig.letGoOfFingers(3);
    CHECK(rig.cursor() == "1:2");
}

TEST_CASE("with Vel. to all, a note of the chord that is not selected keeps its velocity, and a later MIDI key its hit")
{
    WritingRig rig;
    auto& workspace = rig.app.workspace;
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    workspace.select(SlotRect::spanning({0, 0}, {1, 0}));
    workspace.setVelocity(Velocity(96));
    for (int finger = 1; finger <= 3; ++finger)
        rig.touch(finger, chord.at(static_cast<std::size_t>(finger - 1)));
    workspace.setVelocity(Velocity(40)); // Of C and E, but not of G.
    const Press later = workspace.pressKey(Pitch(59), Press::none, KeyTouch{.velocity = Velocity(90)});
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 B-1");
    std::vector<int> velocities;
    for (int track = 0; track < tracksInPattern; ++track)
        velocities.push_back(rig.noteAt(track, 0)->velocity.value());
    CHECK(velocities == std::vector{40, 40, 96, 90});
    rig.letGoOfFingers(3);
    workspace.letGo(later);
    CHECK(rig.cursor() == "1:2");
}

TEST_CASE("Undo and Redo of a change that touches no note leave Velocity as it is while a held chord goes on")
{
    struct Change {
        std::string_view name;
        Command first;
        Command second;
    };
    constexpr InstrumentNumber one(1);
    const std::vector<Change> changes{
        {"Width", setInstrumentControl(one, "width", 30.0), setInstrumentControl(one, "width", 20.0)},
        {"Drum", setInstrumentDrum(one, true), setInstrumentDrum(one, false)},
        {"the colour", setInstrumentColour(one, OwnColour{55, 201, 113}), setInstrumentColour(one, std::nullopt)},
        {"Tempo", setTempo(Tempo(90)), setTempo(Tempo(91))},
        {"Shuffle", setShuffle(Shuffle(60)), setShuffle(Shuffle(61))},
        {"a fader", setTrackVolume(1, Volume(50)), setTrackVolume(1, Volume(51))},
        {"Master", setMasterVolume(Volume(50)), setMasterVolume(Volume(51))},
        {"a send", setSend(1, 0, Volume(50)), setSend(1, 0, Volume(51))},
        {"an effect", setEffect(0, Delay{.left = EchoSteps{5}}), setEffect(0, Delay{.left = EchoSteps{6}})},
        {"a preset", chooseEffectPreset(0, Delay{.left = EchoSteps{5}}, Identity{}),
         chooseEffectPreset(0, Delay{.left = EchoSteps{6}}, Identity{})},
        {"where an effect goes", setEffectGoal(0, ToEffect{1}), setEffectGoal(0, ToMaster{})},
        {"an effect on Master", setMasterEffect(0, Delay{}), switchMasterEffect(0, false)},
        {"MUTE", setMuted(1, true), setMuted(1, false)},
        {"SOLO", setSolo(1, true), setSolo(1, false)},
        {"the volume of four tracks", setTrackGroupVolume(0, Volume(50)), setTrackGroupVolume(0, Volume(51))},
        {"MUTE of four tracks", setTrackGroupMuted(0, true), setTrackGroupMuted(0, false)},
        {"SOLO of four tracks", setTrackGroupSolo(0, true), setTrackGroupSolo(0, false)},
        {"the title", renameSong("Night bus"), renameSong("Day bus")}};
    for (const auto& [name, first, second] : changes)
        for (const std::string_view actions : {"u", "ur", "uu", "uur"}) { // u is Undo, r is Redo.
            CAPTURE(name);
            CAPTURE(actions);
            WritingRig rig;
            auto& workspace = rig.app.workspace;
            REQUIRE(workspace.change(setEffect(1, Reverb{}))); // The delay in FX 1 can go into it.
            workspace.setVelocity(Velocity(96));
            const Press held = workspace.pressKey(Pitch(48), Press::none, KeyTouch{.velocity = Velocity(40)});
            REQUIRE(workspace.change(first));
            REQUIRE(workspace.change(second));
            for (const char action : actions)
                action == 'u' ? workspace.undo() : workspace.redo();
            CHECK(workspace.velocity() == Velocity(96));
            rig.touch(1, 52); // E on the piano of the screen.
            CHECK(workspace.velocity() == Velocity(96));
            CHECK(rig.slotsOn(1) == "C-1 E-1 - -");
            REQUIRE(rig.noteAt(0, 0) != nullptr);
            REQUIRE(rig.noteAt(1, 0) != nullptr);
            CHECK(rig.noteAt(0, 0)->velocity == Velocity(40));
            CHECK(rig.noteAt(1, 0)->velocity == Velocity(96));
            rig.lift(1);
            workspace.letGo(held);
        }
}

TEST_CASE("Undo and Redo of Velocity itself take the slider along with the note while a held chord goes on")
{
    WritingRig rig;
    auto& workspace = rig.app.workspace;
    workspace.setVelocity(Velocity(96));
    const Press held = workspace.pressKey(Pitch(48), Press::none, KeyTouch{.velocity = Velocity(40)});
    workspace.setVelocity(Velocity(60));
    workspace.undo();
    CHECK(workspace.hasOpenChord());
    REQUIRE(rig.noteAt(0, 0) != nullptr);
    CHECK(rig.noteAt(0, 0)->velocity == Velocity(40));
    CHECK(workspace.velocity() == Velocity(40));
    workspace.redo();
    CHECK(workspace.hasOpenChord());
    CHECK(rig.noteAt(0, 0)->velocity == Velocity(60));
    CHECK(workspace.velocity() == Velocity(60));
    rig.touch(1, 52);
    REQUIRE(rig.noteAt(1, 0) != nullptr);
    CHECK(rig.noteAt(1, 0)->velocity == Velocity(60));
    rig.lift(1);
    workspace.letGo(held);
}

TEST_CASE("Undo of a note of a held chord and Undo of a turn without held keys still show the velocity at the cursor")
{
    SUBCASE("Undo of a note of the held chord")
    {
        WritingRig rig;
        auto& workspace = rig.app.workspace;
        workspace.setVelocity(Velocity(96));
        const Press held = workspace.pressKey(Pitch(48), Press::none, KeyTouch{.velocity = Velocity(40)});
        REQUIRE(workspace.change(setInstrumentControl(InstrumentNumber(1), "width", 30.0)));
        rig.touch(1, 52);
        REQUIRE(rig.slotsOn(1) == "C-1 E-1 - -");
        REQUIRE(workspace.velocity() == Velocity(96));
        workspace.undo(); // The note E, so the chord ends and the cursor stays on C.
        CHECK(rig.slotsOn(1) == "C-1 - - -");
        CHECK_FALSE(workspace.hasOpenChord());
        CHECK(workspace.velocity() == Velocity(40));
        rig.lift(1);
        workspace.letGo(held);
    }
    SUBCASE("Undo of a turn without held keys")
    {
        WritingRig rig;
        auto& workspace = rig.app.workspace;
        workspace.setVelocity(Velocity(96));
        rig.put(0, 1, noteWith(60, 40));
        workspace.enterNote(Pitch(48)); // Auto step goes on to the old note, and Velocity stays as it is.
        REQUIRE(rig.cursor() == "1:2");
        REQUIRE(workspace.velocity() == Velocity(96));
        REQUIRE(workspace.change(setInstrumentControl(InstrumentNumber(1), "width", 30.0)));
        workspace.undo();
        CHECK(workspace.velocity() == Velocity(40));
    }
}

TEST_CASE("a key that cannot be written says why and leaves the chord and the cursor alone")
{
    WritingRig rig;
    Ear ear(rig.app.workspace);
    rig.app.workspace.setInstrument(InstrumentNumber(9));
    rig.holdFingers(2);
    CHECK(ear.message == "Choose a sound first.");
    CHECK(rig.notesWritten() == 0);
    rig.letGoOfFingers(2);
    CHECK(rig.cursor() == "1:1");
    CHECK_FALSE(rig.app.editor.canUndo());

    rig.app.workspace.setInstrument(InstrumentNumber(1));
    rig.touch(1, 55);
    rig.app.workspace.setInstrument(InstrumentNumber(9));
    rig.touch(2, 48);
    rig.app.workspace.setInstrument(InstrumentNumber(1));
    rig.touch(3, 52);
    CHECK(rig.slotsOn(1) == "E-1 G-1 - -");
    rig.letGoOfFingers(3);
    CHECK(rig.cursor() == "1:2");
    CHECK(rig.undoAll() == 1);
}

TEST_CASE("when the song has no room for another pattern, a chord in an empty row writes nothing")
{
    WritingRig rig;
    Song song = songWithFourPatterns();
    song.order.at(0).at(3).reset();
    song.patterns.clear();
    for (int number = 0; number < mostPatterns; ++number) {
        Pattern pattern;
        pattern.id = patternWithNumber(number);
        pattern.at({0, 0}) = Note{};
        song.patterns.push_back(pattern);
    }
    REQUIRE(rig.app.workspace.openSong(song).ok());
    Ear ear(rig.app.workspace);
    rig.cursorOn(14, 1);
    rig.holdFingers(3);
    CHECK(rig.keysDown() == "");
    CHECK(rig.tracksHeard() == "");
    rig.letGoOfFingers(3);
    CHECK(ear.message.contains("patterns at most"));
    CHECK(rig.app.editor.song() == song);
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK(rig.cursor() == "14:1");
}

TEST_CASE("a chord in a pattern that stands in two rows is in both, and one Undo takes it out of both")
{
    WritingRig rig;
    Song song = makeNewSong();
    const auto used = std::ranges::find_if(song.order.at(0).patterns, [](const auto& id) { return id.has_value(); });
    REQUIRE(used != song.order.at(0).patterns.end());
    const auto both = *used;
    song.order.at(0).patterns = {both, std::nullopt, both, std::nullopt};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.cursorOn(12, 3); // The last track of the third row.
    rig.holdFingers(3);
    CHECK(rig.slotsOn(3, 3) == "E-1 G-1 - C-1");
    CHECK(rig.slotsOn(3, 1) == "E-1 G-1 - C-1");
    rig.letGoOfFingers(3);
    CHECK(rig.undoAll() == 1);
    CHECK(rig.app.editor.song() == song);
}

namespace {

/// Something that happens while the keys of C-1 and E-1 are held on track 2, step 5, with Auto step on.
struct Meanwhile {
    std::string name;
    std::function<void(WritingRig&)> happen;
    std::string cursorAfterwards; // When the keys are up.
    int undoSteps = 1;
    const char* chordStays = "- C-1 E-1 -";
};

/// Every event, and then two checks: where the cursor is when the keys are up, and that a key that comes before that
/// does not join a chord that is over.
void checkAll(const std::vector<Meanwhile>& events, bool joinsAfterwards)
{
    for (const auto& event : events)
        for (const bool withNewKey : {false, true}) {
            CAPTURE(event.name);
            CAPTURE(withNewKey);
            WritingRig rig;
            rig.openTwoColumns();
            rig.app.workspace.showPlace(1);
            rig.cursorOn(2, 5);
            rig.touch(1, 52);
            rig.touch(2, 48);
            REQUIRE(rig.slotsOn(5) == "- C-1 E-1 -");
            event.happen(rig);
            CHECK(rig.slotsOn(5) == event.chordStays);
            if (withNewKey) {
                const int notes = rig.notesWritten();
                rig.touch(3, 55);
                CHECK((rig.slotsOn(5) == "- C-1 E-1 G-1") == joinsAfterwards);
                CHECK(rig.notesWritten() >= notes);
                if (joinsAfterwards)
                    rig.lift(3);
                rig.letGoOfFingers(2);
                rig.lift(3);
                continue;
            }
            rig.letGoOfFingers(2);
            CHECK(rig.cursor() == event.cursorAfterwards);
            CHECK(rig.tracksHeard() == "");
            CHECK(rig.undoAll() == event.undoSteps);
            CHECK(rig.notesWritten() == 0);
        }
}

} // namespace

TEST_CASE("while a chord is held, Velocity and what touches neither a note nor the cursor let it go on")
{
    const auto edit = [](Command command) {
        return [command](WritingRig& rig) { REQUIRE(rig.app.workspace.change(command)); };
    };
    checkAll({{"nothing", [](auto&) {}, "2:6"},
              {"another instrument", [](auto& rig) { rig.app.workspace.setInstrument(InstrumentNumber(1)); }, "2:6"},
              {"Loop", [](auto& rig) { rig.app.workspace.setLooping(true); }, "2:6"},
              {"Copy", [](auto& rig) { rig.app.workspace.copy(); }, "2:6"},
              {"an octave up", [](auto& rig) { click(rig.area, "Octave up"); }, "2:6"},
              {"a scale", [](auto& rig) { rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::minor}); }, "2:6"},
              {"Play", [](auto& rig) { rig.app.workspace.togglePlay(); }, "2:6"},
              {"another tempo", edit(setTempo(Tempo(90))), "2:6", 2},
              {"the same tempo again", edit(setTempo(Song{}.tempo)), "2:6"},
              {"another shuffle", edit(setShuffle(Shuffle(60))), "2:6", 2},
              {"a fader", edit(setTrackVolume(1, Volume(50))), "2:6", 2},
              {"the master volume", edit(setMasterVolume(Volume(50))), "2:6", 2},
              {"MUTE", edit(setMuted(1, true)), "2:6", 2},
              {"SOLO of another track", edit(setSolo(5, true)), "2:6", 2},
              {"the title", edit(renameSong("Night bus")), "2:6", 2},
              {"the author", edit(setAuthor("Somebody")), "2:6", 2},
              {"the comment", edit(setComment("Too fast?")), "2:6", 2},
              {"the velocity of the lowest note",
               [](auto& rig) { rig.app.workspace.setVelocity(Velocity(30)); }, "2:6", 2},
              {"the velocity that it has already",
               [](auto& rig) { rig.app.workspace.setVelocity(rig.app.workspace.velocity()); }, "2:6"}},
             true);
}

TEST_CASE("a move of the cursor, another selection and any other edit end a chord, and Auto step does not come after")
{
    const auto on = [](auto action) {
        return [action](WritingRig& rig) { action(rig.app.workspace); };
    };
    checkAll({{"a tap on another slot", on([](Workspace& w) { w.tapSlot({9, 20}); }), "10:21"},
              {"the button for the next step", on([](Workspace& w) { w.stepForward(); }), "2:6"},
              {"the button for the step before", on([](Workspace& w) { w.stepBack(); }), "2:4"},
              {"a selection", on([](Workspace& w) { w.select(SlotRect::spanning({1, 4}, {2, 4})); }), "2:5"},
              {"the whole track", on([](Workspace& w) { w.selectTrack(); }), "2:5"},
              {"a finger on the grid",
               on([](Workspace& w) {
                   w.setDragging(true);
                   w.setDragging(false);
               }),
               "2:5"},
              {"the row of another pattern", on([](Workspace& w) { w.selectByTap(1, 2); }), "2:5"},
              {"Glide", on([](Workspace& w) { w.setGlideAtCursor(true); }), "2:5", 2, "- C-1~ E-1 -"},
              {"Set notes, and they have this instrument", on([](Workspace& w) { w.setInstrumentOfNotes(); }), "2:5"},
              {"Set notes with another instrument",
               on([](Workspace& w) {
                   w.change(addInstrument(Instrument{.name = "Other"}));
                   w.setInstrument(InstrumentNumber(2));
                   w.setInstrumentOfNotes();
               }),
               "2:5", 3},
              {"another sound for the instrument",
               on([](Workspace& w) { w.change(replaceInstrument(InstrumentNumber(1), Instrument{.name = "Other"})); }),
               "2:5", 2},
              {"another name for the instrument",
               on([](Workspace& w) { w.change(renameInstrument(InstrumentNumber(1), "Other")); }), "2:5", 2},
              {"an octave up for the lowest note", on([](Workspace& w) { w.transpose(12); }), "2:5", 2, "- C-2 E-1 -"},
              {"Clear", on([](Workspace& w) { w.clear(); }), "2:5", 2, "- - E-1 -"},
              {"a drag of the lowest note",
               on([](Workspace& w) {
                   w.setDragging(true);
                   w.dropSelection({.tracks = 0, .steps = 3}, DragAction::copy);
                   w.setDragging(false);
               }),
               "2:8", 2},
              {"another column", on([](Workspace& w) { w.goToPlace(0); }), "2:5", 1, "- - - -"},
              {"a new column", on([](Workspace& w) { w.change(addColumn(2)); }), "2:5", 2},
              {"a kind of change that no part of the app makes yet",
               on([](Workspace& w) {
                   w.change({"Keep sound", std::nullopt, [](Song& song) -> Status {
                                 song.savedSounds.push_back(song.instruments.front());
                                 return Done{};
                             }});
               }),
               "2:5", 2},
              {"Paste",
               on([](Workspace& w) {
                   w.copy();
                   w.paste();
               }),
               "2:6"}},
             false);
}

TEST_CASE("Write off and on again ends a chord, and Auto step comes at once")
{
    checkAll({{"Write",
               [](auto& rig) {
                   rig.app.workspace.setWriting(false);
                   CHECK(rig.cursor() == "2:6");
                   CHECK(rig.tracksHeard() == "2 3");
                   rig.app.workspace.setWriting(true);
               },
               "2:6"}},
             false);
}

TEST_CASE("what lets go of every key ends a chord as fingers do")
{
    checkAll({{"Stop", playAndStop, "2:6"},
              {"the other set of keys", swapKeys, "2:6"},
              {"another window comes in front and goes again",
               [](auto& rig) {
                   goBehind(rig);
                   comeBack(rig);
               },
               "2:6"}},
             false);
    WritingRig rig;
    rig.holdFingers(2);
    openAnotherSong(rig);
    const Song opened = rig.app.editor.song();
    rig.letGoOfFingers(2);
    CHECK(rig.cursor() == "1:1");
    CHECK(rig.app.editor.song() == opened);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("Undo while keys are held takes out all they have written, and the next key begins a new chord there")
{
    for (const bool hasAutoStep : {true, false}) {
        CAPTURE(hasAutoStep);
        WritingRig rig(hasAutoStep);
        const Song before = rig.app.editor.song();
        rig.cursorOn(4, 32);
        rig.holdFingers(3);
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == before);
        CHECK(rig.tracksHeard() == "1 2 4");
        CHECK(rig.cursor() == "4:32");
        rig.lift(1);
        CHECK(rig.cursor() == "4:32");
        rig.touch(4, 60);
        CHECK(rig.slotsOn(32) == "- - - C-2");
        rig.lift(2);
        rig.lift(3);
        CHECK(rig.cursor() == "4:32");
        rig.lift(4);
        CHECK(rig.cursor() == (hasAutoStep ? "4:1" : "4:32"));
        CHECK(rig.undoAll() == 1);
    }
}

TEST_CASE("Stop note and Break while a chord is held come after it with Auto step, and in its place without")
{
    for (const bool hasAutoStep : {true, false})
        for (const int tracksSelected : {1, 3, 4}) {
            CAPTURE(hasAutoStep);
            CAPTURE(tracksSelected);
            WritingRig rig(hasAutoStep);
            auto& workspace = rig.app.workspace;
            workspace.select(SlotRect::spanning({0, 4}, {tracksSelected - 1, 4}));
            rig.holdFingers(3);
            workspace.enterStop();
            CHECK(rig.slotsOn(5) == (hasAutoStep ? "C-1 E-1 G-1 -" : "stop stop stop -")); // On all of the chord.
            CHECK(rig.slotsOn(6) == (hasAutoStep ? "stop stop stop -" : "- - - -"));
            rig.letGoOfFingers(3);
            CHECK(rig.cursor() == (hasAutoStep ? "1:7" : "1:5"));
            CHECK(rig.undoAll() == 2);
            CHECK(rig.notesWritten() == 0);

            rig.cursorOn(1, 5);
            rig.holdFingers(2);
            workspace.enterBreak();
            CHECK(rig.slotsOn(5) == (hasAutoStep ? "C-1 E-1 - -" : "END E-1 - -"));
            CHECK(rig.slotsOn(6) == (hasAutoStep ? "END - - -" : "- - - -"));
            rig.letGoOfFingers(2);
        }
}

TEST_CASE("while something is dragged on the grid, keys sound together and write nothing")
{
    WritingRig rig;
    rig.app.workspace.setDragging(true);
    rig.holdFingers(4);
    CHECK(rig.tracksHeard() == "1 2 3 4");
    CHECK(rig.notesWritten() == 0);
    rig.app.workspace.setDragging(false);
    rig.letGoOfFingers(4);
    CHECK(rig.cursor() == "1:1");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("the notes of a chord need no keys on the screen")
{
    WritingRig rig;
    auto& workspace = rig.app.workspace;
    std::vector<Press> held;
    for (const int pitch : {Pitch::highest, 60, Pitch::lowest}) // Far outside the keys in view.
        held.push_back(workspace.pressKey(Pitch(pitch)));
    CHECK(rig.slotsOn(1) == "C-0 C-2 C-7 -");
    CHECK(rig.tracksHeard() == "1 2 3");
    for (const Press press : held)
        workspace.letGo(press);
    CHECK(rig.cursor() == "1:2");
    CHECK(rig.undoAll() == 1);
}

TEST_CASE("a song with chords is the same after saving and opening it")
{
    WritingRig rig;
    rig.cursorOn(8, 32);
    rig.holdFingers(4);
    rig.letGoOfFingers(4);
    rig.cursorOn(1, 1);
    rig.holdFingers(3);
    const SoundRules rules;
    const auto text = songToText(rig.app.editor.song(), rules); // While keys are still held.
    REQUIRE(text.ok());
    rig.letGoOfFingers(3);
    const auto slots = rig.app.workspace.shownSlots();
    const auto opened = songFromText(text.value(), rules);
    REQUIRE(opened.ok());
    REQUIRE(rig.app.workspace.openSong(opened.value().song).ok());
    CHECK(rig.app.workspace.shownSlots() == slots);
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.slotsOn(32, 2) == "E-1 G-1 B-1 C-1");
}

TEST_CASE("a computer key and the mouse on one pitch: letting go of the mouse leaves the key sounding")
{
    WritingRig rig;
    rig.press('Z'); // C-1 on the two rows.
    rig.mouseOn(48);
    CHECK(rig.tracksHeard() == "1");
    const auto sent = rig.app.engine.commandsSent();
    rig.mouseUp();
    CHECK(rig.app.engine.commandsSent() == sent);
    CHECK(rig.tracksHeard() == "1");
    rig.letGoOf('Z');
    CHECK(rig.tracksHeard() == "");
}

TEST_CASE("the same pitch held by two keys sounds on until the last of them is up, in either order and without a new start")
{
    for (const bool secondGoesFirst : {true, false})
        for (const bool byMouse : {true, false}) {
            CAPTURE(secondGoesFirst);
            CAPTURE(byMouse);
            WritingRig rig;
            rig.touch(1, 48);
            rig.touch(2, 52);
            const auto beforeSecond = rig.app.engine.commandsSent();
            if (byMouse)
                rig.mouseOn(52);
            else
                rig.touch(3, 52);
            CHECK(rig.app.engine.commandsSent() == beforeSecond + 1); // A new press starts the note again.
            CHECK(rig.tracksHeard() == "1 2");
            const auto liftSecond = [&] {
                if (byMouse)
                    rig.mouseUp();
                else
                    rig.lift(3);
            };
            if (secondGoesFirst) {
                const auto sent = rig.app.engine.commandsSent();
                liftSecond();
                CHECK(rig.app.engine.commandsSent() == sent); // Not even a new start.
                CHECK(rig.tracksHeard() == "1 2");
                rig.lift(2);
                CHECK(rig.tracksHeard() == "1");
            } else {
                rig.lift(2);
                CHECK(rig.tracksHeard() == "1 2");
                liftSecond();
                CHECK(rig.tracksHeard() == "1");
            }
            rig.lift(1);
            CHECK(rig.tracksHeard() == "");
        }
}

TEST_CASE("three keys on one pitch keep it sounding until all three are up, in every order")
{
    std::array order{1, 2, 3};
    do {
        CAPTURE(order);
        WritingRig rig;
        for (int finger = 1; finger <= 3; ++finger)
            rig.touch(finger, 52);
        CHECK(rig.tracksHeard() == "1");
        int left = 3;
        for (const int finger : order) {
            const auto sent = rig.app.engine.commandsSent();
            rig.lift(finger);
            --left;
            if (left > 0) {
                CHECK(rig.app.engine.commandsSent() == sent);
                CHECK(rig.tracksHeard() == "1");
            } else {
                CHECK(rig.tracksHeard() == "");
            }
        }
    } while (std::next_permutation(order.begin(), order.end()));
}

TEST_CASE("a finger that slides keeps its track when a lower track becomes free, also when that track is muted")
{
    WritingRig rig;
    REQUIRE(rig.app.workspace.change(setMuted(1, true))); // Track 2.
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.touch(3, 55);
    CHECK(rig.tracksHeard() == "1 3");
    rig.touch(2, 48); // E slides onto C, which frees track 2.
    CHECK(rig.tracksHeard() == "1 3");
    rig.touch(3, 57); // G slides to A, which must stay on track 3.
    CHECK(rig.tracksHeard() == "1 3");
    CHECK(rig.keysDown() == "C-1 A-1");
}

TEST_CASE("a tapped note of a chord keeps its track, so that it takes none from a newer key when it comes again")
{
    WritingRig rig;
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.lift(2);
    rig.touch(3, 55);
    CHECK(rig.tracksHeard() == "1 3");
    rig.touch(2, 52);
    CHECK(rig.tracksHeard() == "1 2 3");
}

TEST_CASE("a new chord after moving the cursor does not take the track of an older held key")
{
    {
        WritingRig rig;
        rig.touch(1, 48);
        rig.cursorOn(1, 2); // One step forward on the same track.
        rig.touch(2, 52);
        CHECK(rig.tracksHeard() == "1 2");
        rig.lift(1);
        rig.lift(2);
    }
    {
        WritingRig rig;
        rig.touch(1, 48);
        rig.touch(2, 52);
        CHECK(rig.tracksHeard() == "1 2");
        rig.cursorOn(2, 1); // Another track of the same row, where the older key sounds.
        rig.touch(3, 55);
        CHECK(rig.tracksHeard() == "1 2 3");
        rig.lift(3);
        rig.lift(1);
        rig.lift(2);
    }
}

TEST_CASE("with four older keys held, a new chord is silent and writes nothing")
{
    WritingRig rig;
    rig.holdFingers(4);
    const auto slotsBefore = rig.slotsOn(1);
    const auto keysBefore = rig.keysDown();
    rig.cursorOn(2, 2);
    rig.touch(5, 62);
    CHECK(rig.tracksHeard() == "1 2 3 4");
    CHECK(rig.keysDown() == keysBefore);
    CHECK(rig.slotsOn(1) == slotsBefore);
    CHECK(rig.slotsOn(2) == "- - - -");
    rig.lift(5);
    CHECK(rig.tracksHeard() == "1 2 3 4"); // The older keys still sound.
    rig.letGoOfFingers(4);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.undoAll() == 1);
}

TEST_CASE("a finger that slides onto a number without an instrument sounds and writes nothing, and still counts in the chord")
{
    for (const bool fingerOnFGoesFirst : {true, false}) {
        CAPTURE(fingerOnFGoesFirst);
        WritingRig rig;
        Song song = rig.app.editor.song();
        song.findPattern(*song.order.at(0).at(0))->at({0, 0}) = Stop{};
        song.findPattern(*song.order.at(0).at(0))->at({1, 0}) =
            Note{.pitch = Pitch(74), .velocity = Velocity(20), .glide = true};
        REQUIRE(rig.app.workspace.openSong(song).ok());
        const Song before = rig.app.editor.song();
        rig.cursorOn(1, 1);
        rig.touch(1, 48);
        rig.touch(2, 52);
        REQUIRE(rig.slotsOn(1) == "C-1 E-1 - -");
        rig.app.workspace.setInstrument(InstrumentNumber(9));
        Ear ear(rig.app.workspace);
        rig.touch(2, 53); // E slides to F.
        CHECK(rig.slotsOn(1) == "C-1 E-1 - -");
        CHECK(ear.message == "Choose a sound first.");
        CHECK(rig.tracksHeard() == "1 2");
        if (fingerOnFGoesFirst) {
            rig.lift(2);
            CHECK(rig.cursor() == "1:1");
            CHECK(rig.tracksHeard() == "1");
            rig.lift(1);
            CHECK(rig.cursor() == "1:2");
        } else {
            rig.lift(1);
            CHECK(rig.cursor() == "1:1");
            CHECK(rig.tracksHeard() == "2");
            rig.lift(2);
            CHECK(rig.cursor() == "1:2");
        }
        CHECK(rig.tracksHeard() == "");
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == before);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("a finger that slides on from a number without an instrument changes only its own note, and back again")
{
    WritingRig rig;
    Song song = rig.app.editor.song();
    song.findPattern(*song.order.at(0).at(0))->at({0, 0}) = Stop{};
    song.findPattern(*song.order.at(0).at(0))->at({1, 0}) =
        Note{.pitch = Pitch(74), .velocity = Velocity(20), .glide = true};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    const Song before = rig.app.editor.song();
    rig.cursorOn(1, 1);
    rig.touch(1, 48);
    rig.touch(2, 52);
    rig.app.workspace.setInstrument(InstrumentNumber(9));
    Ear ear(rig.app.workspace);
    rig.touch(2, 53); // E to F, with no instrument.
    CHECK(rig.slotsOn(1) == "C-1 E-1 - -");
    CHECK(ear.message == "Choose a sound first.");
    rig.app.workspace.setInstrument(InstrumentNumber(1));
    rig.touch(2, 55); // F to G, with an instrument again.
    CHECK(rig.slotsOn(1) == "C-1 G-1 - -");
    CHECK(rig.tracksHeard() == "1 2");
    rig.touch(2, 52); // Back to E.
    CHECK(rig.slotsOn(1) == "C-1 E-1 - -");
    CHECK(rig.tracksHeard() == "1 2");
    rig.lift(1);
    rig.lift(2);
    CHECK(rig.cursor() == "1:2");
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a click on a selection that changes nothing ends the chord as it is")
{
    WritingRig rig;
    const SlotRect whole = SlotRect::wholeTrack(1);
    rig.app.workspace.select(whole); // As a click on the label of track 2 does.
    CHECK(rig.cursor() == "2:1");
    rig.touch(1, 48);
    rig.app.workspace.select(whole); // The same label again.
    rig.lift(1);
    CHECK(rig.cursor() == "2:1");
    CHECK(rig.app.workspace.selection() == whole);
    CHECK(rig.undoAll() == 1);

    rig.app.workspace.select(whole);
    rig.touch(1, 48);
    rig.app.workspace.select(whole);
    rig.touch(2, 52); // Before the first key is up, and an Undo step of its own.
    rig.lift(1);
    rig.lift(2);
    CHECK(rig.undoAll() == 2);
}

TEST_CASE("a mouse that slides off a pitch shared with a computer key leaves the key sounding")
{
    WritingRig rig;
    const Song before = rig.app.editor.song();
    rig.press('Z'); // C-1.
    rig.mouseOn(48);
    CHECK(rig.tracksHeard() == "1");
    CHECK(rig.keysDown() == "C-1");
    CHECK(rig.slotsOn(1) == "C-1 - - -");
    CHECK(rig.cursor() == "1:1");

    rig.mouseOn(50); // The mouse slides from C to D.
    CHECK(rig.tracksHeard() == "1 2");
    CHECK(rig.keysDown() == "C-1 D-1");
    CHECK(rig.slotsOn(1) == "C-1 D-1 - -");
    CHECK(rig.cursor() == "1:1");

    rig.mouseUp();
    CHECK(rig.tracksHeard() == "1");
    CHECK(rig.keysDown() == "C-1");
    CHECK(rig.slotsOn(1) == "C-1 D-1 - -");
    CHECK(rig.cursor() == "1:1");

    rig.letGoOf('Z');
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.keysDown() == "");
    CHECK(rig.slotsOn(1) == "C-1 D-1 - -");
    CHECK(rig.cursor() == "1:2");
    CHECK(rig.undoAll() == 1);
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("after the chord ends, a computer key and the mouse on one pitch still sound on when the mouse goes")
{
    for (const bool byLabel : {false, true}) {
        CAPTURE(byLabel);
        WritingRig rig;
        rig.press('Z'); // C-1.
        rig.mouseOn(48);
        REQUIRE(rig.tracksHeard() == "1");
        if (byLabel) {
            const SlotRect whole = SlotRect::wholeTrack(1); // The label of track 2.
            rig.app.workspace.select(whole);
            CHECK(rig.cursor() == "2:1");
            CHECK(rig.app.workspace.selection() == whole);
        } else {
            rig.cursorOn(3, 2);
            CHECK(rig.cursor() == "3:2");
        }
        CHECK(rig.tracksHeard() == "1");
        CHECK(rig.slotsOn(1) == "C-1 - - -");

        const auto sent = rig.app.engine.commandsSent();
        rig.mouseUp();
        CHECK(rig.app.engine.commandsSent() == sent);
        CHECK(rig.tracksHeard() == "1");
        CHECK(rig.keysDown() == "C-1");
        CHECK(rig.slotsOn(1) == "C-1 - - -");
        CHECK(rig.cursor() == (byLabel ? "2:1" : "3:2"));

        rig.letGoOf('Z');
        CHECK(rig.tracksHeard() == "");
        CHECK(rig.keysDown() == "");
        CHECK(rig.cursor() == (byLabel ? "2:1" : "3:2"));
        if (byLabel)
            CHECK(rig.app.workspace.selection() == SlotRect::wholeTrack(1));
    }
}

TEST_CASE("a finger that slides alone stays on its track when a lower track is free")
{
    WritingRig rig(false);
    Song song = makeNewSong();
    song.tracks.at(0).mute = true; // Track 1.
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.cursorOn(1, 1);
    rig.touch(1, 48);
    rig.touch(2, 52);
    CHECK(rig.tracksHeard() == "2");
    CHECK(rig.keysDown() == "C-1 E-1");
    CHECK(rig.slotsOn(1) == "C-1 E-1 - -");

    rig.lift(1);
    CHECK(rig.tracksHeard() == "2");
    CHECK(rig.keysDown() == "E-1");
    CHECK(rig.slotsOn(1) == "C-1 E-1 - -");
    CHECK(rig.cursor() == "1:1");

    rig.touch(2, 53); // E slides to F.
    CHECK(rig.tracksHeard() == "2");
    CHECK(rig.keysDown() == "F-1");
    CHECK(rig.slotsOn(1) == "F-1 E-1 - -");
    CHECK(rig.cursor() == "1:1");

    rig.lift(2);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.keysDown() == "");
    CHECK(rig.slotsOn(1) == "F-1 E-1 - -");
    CHECK(rig.cursor() == "1:1");
    CHECK(rig.undoAll() == 2);
    CHECK_FALSE(rig.app.editor.canUndo());
}

namespace {

/// What can be heard and seen, and what Undo would take back.
struct Everything {
    explicit Everything(WritingRig& rig)
        : sound(rig.tracksHeard()),
          light(rig.keysDown()),
          commands(rig.app.engine.commandsSent()),
          song(rig.app.editor.song()),
          cursor(rig.app.workspace.cursor()),
          selection(rig.app.workspace.selection()),
          canUndo(rig.app.editor.canUndo())
    {
    }
    bool operator==(const Everything&) const = default;

    juce::String sound, light;
    std::uint64_t commands;
    Song song;
    SlotPosition cursor;
    SlotRect selection;
    bool canUndo;
};

struct FingerOn {
    int finger;
    int pitch;
};

struct Situation {
    const char* name;
    std::vector<FingerOn> held;
    std::function<void(WritingRig&)> comeAbout;
};

std::vector<Situation> situationsOfKeys()
{
    return {
        {"nothing is held", {}, [](auto&) {}},
        {"a chord with room", {{1, 48}, {2, 52}}, [](auto& rig) { rig.holdFingers(2); }},
        {"a full chord", {{1, 48}, {2, 52}, {3, 55}, {4, 59}}, [](auto& rig) { rig.holdFingers(4); }},
        {"a full chord with one key up",
         {{1, 48}, {2, 52}, {3, 55}},
         [](auto& rig) {
             rig.holdFingers(4);
             rig.lift(4);
         }},
        {"two keys on one pitch",
         {{1, 48}, {2, 48}},
         [](auto& rig) {
             rig.touch(1, 48);
             rig.touch(2, 48);
         }},
        {"the cursor has moved",
         {{1, 52}},
         [](auto& rig) {
             rig.touch(1, 52);
             rig.cursorOn(3, 2);
         }},
        {"another track is chosen",
         {{1, 52}},
         [](auto& rig) {
             rig.touch(1, 52);
             rig.app.workspace.select(SlotRect::wholeTrack(2));
         }},
        {"a newer chord is open",
         {{1, 52}, {2, 57}},
         [](auto& rig) {
             rig.touch(1, 52);
             rig.cursorOn(3, 2);
             rig.touch(2, 57);
         }},
        {"one key is from before Write was switched",
         {{1, 52}, {2, 57}},
         [](auto& rig) {
             rig.app.workspace.setWriting(!rig.app.workspace.isWriting());
             rig.touch(1, 52);
             rig.app.workspace.setWriting(!rig.app.workspace.isWriting());
             rig.touch(2, 57);
         }},
    };
}

/// All that happens from here on, when the fingers go up one after the other.
std::vector<Everything> letGoOf(const std::vector<FingerOn>& fingers, WritingRig& rig)
{
    std::vector<Everything> all;
    for (const auto& one : fingers) {
        rig.lift(one.finger);
        all.emplace_back(rig);
    }
    while (rig.app.editor.canUndo()) {
        rig.app.workspace.undo();
        all.emplace_back(rig);
    }
    return all;
}

} // namespace

TEST_CASE("a key with no instrument changes nothing that is heard, seen or written, wherever a finger comes from")
{
    constexpr int newFinger = 9;
    for (const auto& situation : situationsOfKeys())
        for (const bool isWriting : {true, false}) {
            CAPTURE(situation.name);
            CAPTURE(isWriting);
            const auto comeAbout = [&](WritingRig& rig) {
                rig.app.workspace.setWriting(isWriting);
                situation.comeAbout(rig);
                rig.app.workspace.setInstrument(InstrumentNumber(9));
            };
            std::vector<Everything> without;
            {
                WritingRig rig;
                comeAbout(rig);
                without = letGoOf(situation.held, rig);
            }
            auto fingers = situation.held;
            fingers.push_back({newFinger, 0});
            for (const auto& [finger, from] : fingers)
                for (const int pitch : {62, 48, 52}) { // The last two can be held by another finger.
                    if (pitch == from)
                        continue;
                    CAPTURE(finger);
                    CAPTURE(pitch);
                    WritingRig rig;
                    comeAbout(rig);
                    const Everything before(rig);
                    Ear ear(rig.app.workspace);
                    rig.touch(finger, pitch);
                    CHECK(ear.message == "Choose a sound first.");
                    CHECK(Everything(rig) == before);
                    if (finger == newFinger)
                        rig.lift(newFinger);
                    CHECK(letGoOf(situation.held, rig) == without);
                }
        }
}

TEST_CASE("a key with no instrument does not hold up the end of a chord, and stays silent until it is pressed again")
{
    WritingRig rig;
    rig.touch(1, 48);
    rig.app.workspace.setInstrument(InstrumentNumber(9));
    rig.touch(2, 52);
    CHECK(rig.keysDown() == "C-1");
    rig.lift(1);
    CHECK(rig.cursor() == "1:2");
    rig.app.workspace.setInstrument(InstrumentNumber(1));
    rig.touch(2, 53);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.keysDown() == "");
    CHECK(rig.notesWritten() == 1);
    rig.lift(2);
    rig.touch(2, 53);
    CHECK(rig.slotsOn(2) == "F-1 - - -");
}

TEST_CASE("a held key whose chord is over sounds on when its finger slides onto a key with no instrument, and slides on")
{
    WritingRig rig;
    rig.touch(1, 52);
    rig.cursorOn(3, 2);
    rig.app.workspace.setInstrument(InstrumentNumber(9));
    rig.touch(1, 53); // E slides to F.
    CHECK(rig.tracksHeard() == "1");
    rig.app.workspace.setInstrument(InstrumentNumber(1));
    rig.touch(1, 55); // And on to G.
    CHECK(rig.tracksHeard() == "1");
    CHECK(rig.keysDown() == "G-1");
    CHECK(rig.slotsOn(1) == "E-1 - - -");
    CHECK(rig.slotsOn(2) == "- - G-1 -");
    rig.lift(1);
    CHECK(rig.tracksHeard() == "");
}

TEST_CASE("a finger that moves about on a key with no instrument gets the message once, and can go back to its own key")
{
    WritingRig rig;
    rig.touch(1, 52);
    rig.app.workspace.setInstrument(InstrumentNumber(9));
    const Everything before(rig);
    Ear ear(rig.app.workspace);
    rig.touch(1, 53);
    CHECK(ear.message == "Choose a sound first.");
    ear.message.clear();
    rig.touch(1, 53); // It only moves a little.
    rig.touch(1, 52); // Back on the key that it has held all the time.
    CHECK(ear.message.isEmpty());
    CHECK(Everything(rig) == before);
    rig.touch(1, 53);
    CHECK(ear.message == "Choose a sound first.");
}

TEST_CASE("a finger that slides onto a key with no instrument keeps the written E sounding until it goes up")
{
    WritingRig rig;
    const Song before = rig.app.editor.song();
    rig.cursorOn(1, 1);
    rig.touch(1, 52);
    rig.app.workspace.setInstrument(InstrumentNumber(9));
    Ear ear(rig.app.workspace);
    rig.touch(1, 53); // E slides to F.
    CHECK(ear.message == "Choose a sound first.");
    CHECK(rig.tracksHeard() == "1");
    CHECK(rig.keysDown() == "E-1");
    CHECK(rig.slotsOn(1) == "E-1 - - -");
    CHECK(rig.cursor() == "1:1");

    rig.lift(1);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.keysDown() == "");
    CHECK(rig.slotsOn(1) == "E-1 - - -");
    CHECK(rig.cursor() == "1:2");
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a finger that slides on from a key with no instrument to one that can play writes its own step")
{
    WritingRig rig;
    const Song before = rig.app.editor.song();
    rig.cursorOn(1, 1);
    rig.touch(1, 52);
    rig.app.workspace.setInstrument(InstrumentNumber(9));
    Ear ear(rig.app.workspace);
    rig.touch(1, 53);
    CHECK(ear.message == "Choose a sound first.");
    CHECK(rig.slotsOn(1) == "E-1 - - -");
    CHECK(rig.cursor() == "1:1");

    rig.app.workspace.setInstrument(InstrumentNumber(1));
    rig.touch(1, 55); // F slides to G.
    CHECK(rig.tracksHeard() == "1");
    CHECK(rig.keysDown() == "G-1");
    CHECK(rig.slotsOn(1) == "E-1 - - -");
    CHECK(rig.slotsOn(2) == "G-1 - - -");
    CHECK(rig.cursor() == "1:2");

    rig.lift(1);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.keysDown() == "");
    CHECK(rig.slotsOn(1) == "E-1 - - -");
    CHECK(rig.slotsOn(2) == "G-1 - - -");
    CHECK(rig.cursor() == "1:3");
    rig.app.workspace.undo();
    CHECK(rig.slotsOn(2) == "- - - -");
    CHECK(rig.slotsOn(1) == "E-1 - - -");
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
}

namespace {

/// The pitches that the left channel sounds, out of a few that are far apart so that a short window tells them apart.
struct PitchListener {
    static constexpr int frames = 2048;
    std::vector<Pitch> pitches{Pitch(48), Pitch(60), Pitch(72), Pitch(84), Pitch(96)};
    std::vector<std::vector<double>> windows; // Cos and sine with a Hann window, for each pitch.

    PitchListener()
    {
        constexpr double pi = 3.14159265358979323846;
        for (const Pitch pitch : pitches) {
            const double frequency = 440.0 * std::pow(2.0, (pitch.value() - 69) / 12.0);
            std::vector<double> cosines(static_cast<std::size_t>(frames));
            std::vector<double> sines(static_cast<std::size_t>(frames));
            for (int frame = 0; frame < frames; ++frame) {
                const double window = 0.5 - 0.5 * std::cos(2 * pi * frame / (frames - 1));
                const double angle = 2 * pi * frequency * frame / Rig::sampleRate;
                cosines[static_cast<std::size_t>(frame)] = window * std::cos(angle);
                sines[static_cast<std::size_t>(frame)] = window * std::sin(angle);
            }
            windows.push_back(std::move(cosines));
            windows.push_back(std::move(sines));
        }
    }

    std::set<int> heardIn(const std::vector<float>& samples) const
    {
        std::vector<double> strengths;
        double loudest = 0;
        for (std::size_t at = 0; at < pitches.size(); ++at) {
            const auto& cosines = windows.at(2 * at);
            const auto& sines = windows.at(2 * at + 1);
            double real = 0;
            double imaginary = 0;
            for (int frame = 0; frame < frames; ++frame) {
                const double sample = samples.at(static_cast<std::size_t>(frame));
                real += sample * cosines.at(static_cast<std::size_t>(frame));
                imaginary += sample * sines.at(static_cast<std::size_t>(frame));
            }
            const double strength = std::hypot(real, imaginary);
            strengths.push_back(strength);
            loudest = std::max(loudest, strength);
        }
        std::set<int> heard;
        if (loudest > 10)
            for (std::size_t at = 0; at < pitches.size(); ++at)
                if (strengths.at(at) > loudest * 0.1)
                    heard.insert(pitches.at(at).value());
        return heard;
    }
};

std::string listOf(const std::set<int>& pitches)
{
    std::string list;
    for (const int pitch : pitches)
        list += (list.empty() ? "" : " ") + std::to_string(pitch);
    return list;
}

} // namespace

TEST_CASE("random sequences keep the sounding pitches and tracks in step with the held keys")
{
    constexpr int sequenceCount = 200;
    constexpr int settleFrames = 6000;
    const PitchListener listener;
    WritingRig rig(false);
    REQUIRE(rig.app.workspace.change(addInstrument({.name = "Sine", .controls = {{"waveform", "sine"}}})));
    rig.app.workspace.setInstrument(InstrumentNumber(2));
    std::mt19937 random(20261226);
    const auto next = [&random](int count) { return static_cast<int>(random() % static_cast<unsigned>(count)); };
    std::vector<float> settleLeft(settleFrames);
    std::vector<float> settleRight(settleFrames);
    std::vector<float> left(PitchListener::frames);
    std::vector<float> right(PitchListener::frames);

    struct Active {
        Press press = Press::none;
        Pitch onKey = Pitch(Pitch::lowest);
    };
    std::array<std::optional<Active>, 5> keys;

    const auto measure = [&] {
        rig.app.engine.process(settleLeft.data(), settleRight.data(), settleFrames);
        rig.app.engine.takeLevels();
        rig.app.engine.process(left.data(), right.data(), PitchListener::frames);
        const Levels levels = rig.app.engine.takeLevels();
        int tracks = 0;
        for (const float level : levels.tracks)
            tracks += level > silent ? 1 : 0;
        return std::pair(listener.heardIn(left), tracks);
    };

    for (int sequence = 0; sequence < sequenceCount; ++sequence) {
        keys.fill(std::nullopt);
        rig.app.workspace.setWriting(true);
        rig.app.workspace.setInstrument(InstrumentNumber(2));
        rig.app.workspace.select(SlotRect::single({0, 0}));
        std::string trace = "sequence " + std::to_string(sequence) + ":";
        const int actionCount = 5 + next(6);
        for (int action = 0; action < actionCount; ++action) {
            std::vector<int> active;
            for (int at = 0; at < static_cast<int>(keys.size()); ++at)
                if (keys.at(static_cast<std::size_t>(at)))
                    active.push_back(at);
            int choice = next(6);
            if ((choice == 1 || choice == 2) && active.empty())
                choice = 0;
            std::string what;
            switch (choice) {
            case 0: { // Press a key, sometimes the pitch of a key that is held already.
                std::vector<int> free;
                for (int at = 0; at < static_cast<int>(keys.size()); ++at)
                    if (!keys.at(static_cast<std::size_t>(at)))
                        free.push_back(at);
                if (free.empty())
                    break;
                Pitch pitch = listener.pitches.at(static_cast<std::size_t>(next(static_cast<int>(listener.pitches.size()))));
                std::vector<Pitch> held;
                for (const int at : active)
                    held.push_back(keys.at(static_cast<std::size_t>(at))->onKey);
                if (!held.empty() && next(3) == 0)
                    pitch = held.at(static_cast<std::size_t>(next(static_cast<int>(held.size()))));
                const bool good = rig.app.workspace.instrument() == InstrumentNumber(2);
                const Press press = rig.app.workspace.pressKey(pitch);
                what = "press " + std::to_string(pitch.value());
                if (!good)
                    CHECK(press == Press::none);
                if (press != Press::none)
                    keys.at(static_cast<std::size_t>(free.front())) = Active{.press = press, .onKey = pitch};
                break;
            }
            case 1: { // Let go of a key.
                const int at = active.at(static_cast<std::size_t>(next(static_cast<int>(active.size()))));
                const Active old = *keys.at(static_cast<std::size_t>(at));
                what = "let go " + std::to_string(old.onKey.value());
                rig.app.workspace.letGo(old.press);
                keys.at(static_cast<std::size_t>(at)).reset();
                break;
            }
            case 2: { // Slide a key to another pitch.
                const int at = active.at(static_cast<std::size_t>(next(static_cast<int>(active.size()))));
                const Active old = *keys.at(static_cast<std::size_t>(at));
                Pitch pitch = listener.pitches.at(static_cast<std::size_t>(next(static_cast<int>(listener.pitches.size()))));
                if (pitch == old.onKey)
                    pitch = listener.pitches.at(static_cast<std::size_t>(
                        (static_cast<int>(std::ranges::find(listener.pitches, pitch) - listener.pitches.begin()) + 1) %
                        static_cast<int>(listener.pitches.size())));
                what = "slide " + std::to_string(old.onKey.value()) + " to " + std::to_string(pitch.value());
                const bool good = rig.app.workspace.instrument() == InstrumentNumber(2);
                const Press fresh = rig.app.workspace.pressKey(pitch, old.press);
                if (!good) {
                    CHECK(fresh == old.press); // The finger still holds the key that it came from.
                    break;
                }
                rig.app.workspace.letGo(old.press);
                keys.at(static_cast<std::size_t>(at)).reset();
                if (fresh != Press::none)
                    keys.at(static_cast<std::size_t>(at)) = Active{.press = fresh, .onKey = pitch};
                break;
            }
            case 3: { // Move the cursor.
                const int track = next(tracksInPattern);
                const int step = next(2);
                what = "cursor " + std::to_string(track + 1) + ":" + std::to_string(step + 1);
                rig.app.workspace.select(SlotRect::single({track, step}));
                break;
            }
            case 4: { // Choose an instrument that is there, or one that is not.
                const InstrumentNumber chosen = next(2) == 0 ? InstrumentNumber(2) : InstrumentNumber(9);
                what = "instrument " + std::to_string(chosen.value());
                rig.app.workspace.setInstrument(chosen);
                break;
            }
            default: { // Switch Write.
                what = rig.app.workspace.isWriting() ? "Write off" : "Write on";
                rig.app.workspace.setWriting(!rig.app.workspace.isWriting());
                break;
            }
            }
            trace += " " + what + ";";
            std::set<int> expected;
            for (const auto& key : keys)
                if (key)
                    expected.insert(key->onKey.value());
            const auto [heard, tracks] = measure();
            CAPTURE(trace);
            CAPTURE(expected);
            CHECK(listOf(heard) == listOf(expected));
            CHECK(tracks == static_cast<int>(expected.size())); // One for each pitch, however many keys hold it.
        }
        for (int at = 0; at < static_cast<int>(keys.size()); ++at) {
            if (!keys.at(static_cast<std::size_t>(at)))
                continue;
            const Active old = *keys.at(static_cast<std::size_t>(at));
            rig.app.workspace.letGo(old.press);
            keys.at(static_cast<std::size_t>(at)).reset();
        }
        const auto [heard, tracks] = measure();
        CAPTURE(trace);
        CHECK(listOf(heard).empty());
        CHECK(tracks == 0);
    }
}

TEST_CASE("a preview on C that a key takes over does not outlive the deadline or the keys")
{
    for (const bool keysGoUpLater : {false, true}) {
        CAPTURE(keysGoUpLater);
        WritingRig rig;
        rig.cursorOn(1, 1);
        rig.touch(1, 48); // C.
        rig.touch(2, 52); // E.
        rig.lift(1);      // Keep E.
        CHECK(rig.tracksHeard() == "2");
        const auto note = rig.app.workspace.noteAtCursor();
        REQUIRE(note.has_value());
        rig.app.workspace.hearChosenPreset(*note); // Previews C on the cursor's track for 500 ms.
        rig.touch(1, 48);                          // C again, within that time.
        if (keysGoUpLater) {
            Rig::waitForTimers(600);
            CHECK(rig.tracksHeard() == "1 2");
        }
        rig.lift(2);
        rig.lift(1);
        CHECK(rig.tracksHeard() == "");
        Rig::waitForTimers(600);
        CHECK(rig.tracksHeard() == "");
    }
}
