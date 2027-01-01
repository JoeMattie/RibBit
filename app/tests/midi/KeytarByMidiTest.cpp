// With Keytar on, a MIDI keyboard plays the two rows of keys.

#include "MidiRig.h"

#include <functional>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct KeytarRig : MidiRig {
    explicit KeytarRig(bool withAutoStep = true) : MidiRig(withAutoStep, true) {}

    /// What a hit writes, such as "C-1". Empty when it neither writes nor sounds.
    juce::String written(int number)
    {
        const auto step = app.workspace.cursor().step;
        hit(number);
        const bool isSilent = tracksHeard().isEmpty();
        letGoOfKey(number);
        const auto* note = noteAt(0, step);
        CHECK(isSilent == (note == nullptr));
        return note != nullptr ? piano::nameOf(note->pitch) : "";
    }

    /// Whether a key of one of the rows is green.
    bool isGreen(Key key)
    {
        const auto picture = pictureOfKeys();
        const TwoRowLayout layout;
        const int y = key.row == KeyRow::top ? picture.getHeight() / 10 : picture.getHeight() * 19 / 20;
        int pixels = 0;
        for (int x = 0; x < picture.getWidth(); ++x)
            if (picture.getPixelAt(x, y) == look::colour::active)
                pixels += layout.keyAt(juce::Point{x, y}.toFloat(), keys().firstKey(),
                                       picture.getBounds().toFloat()) == key;
        return pixels > 2;
    }
};

} // namespace

TEST_CASE("on the Keytar, white MIDI keys play one semitone each, and black ones the note 5 above the white key before")
{
    KeytarRig rig;
    juce::StringArray white, black;
    for (const int number : {48, 50, 52, 53, 55, 57, 59, 60, 62})
        white.add(rig.written(number));
    for (const int number : {49, 51, 54, 56, 58, 61})
        black.add(rig.written(number));
    CHECK(white.joinIntoString(" ") == "C-1 C#1 D-1 D#1 E-1 F-1 F#1 G-1 G#1");
    CHECK(black.joinIntoString(" ") == "F-1 F#1 G#1 A-1 A#1 C-2"); // G-1 and B-1 would lie where a piano has a gap.
}

TEST_CASE("on the Keytar, a chord has the same shape on the white MIDI keys for every root")
{
    KeytarRig rig;
    const auto chordOn = [&rig](std::vector<int> numbers) {
        const int step = rig.app.workspace.cursor().step + 1;
        for (const int number : numbers)
            rig.hit(number);
        for (const int number : numbers)
            rig.letGoOfKey(number);
        return rig.slotsOn(step);
    };
    CHECK(chordOn({48, 55, 60}) == "C-1 E-1 G-1 -");
    CHECK(chordOn({50, 57, 62}) == "C#1 F-1 G#1 -"); // One white key to the right.
    CHECK(chordOn({52, 59, 64}) == "D-1 F#1 A-1 -");
}

TEST_CASE("the Octave buttons, [ and ] move the Keytar and the MIDI keyboard together")
{
    KeytarRig rig;
    CHECK(rig.written(48) == "C-1");
    find(rig.area, "Octave up").onClick();
    CHECK(rig.written(48) == "C-2");
    CHECK(rig.written(49) == "F-2");
    find(rig.area, "Octave down").onClick();
    rig.press('[');
    rig.letGoOf('[');
    CHECK(rig.written(48) == "C-0");
    rig.press(']');
    rig.letGoOf(']');
    CHECK(rig.written(48) == "C-1");
}

TEST_CASE("on the Keytar, MIDI keys below C-0 and above C-7 are silent and write nothing, and all others play")
{
    const TwoRowLayout layout;
    for (int start = Pitch::lowest; start <= 96; start += semitonesPerOctave)
        for (int number = 0; number < 128; ++number) {
            CAPTURE(start);
            CAPTURE(number);
            const Pitch inOctave(Pitch::lowest + number % 12);
            const int whiteKeys = (number / 12 - 4) * 7 + piano::whiteKeyOf(inOctave);
            const int wanted = start + whiteKeys + (piano::isBlack(inOctave) ? 5 : 0);
            const auto key = layout.keyOfMidi(number, Pitch(start));
            CHECK(key.has_value() == (wanted >= Pitch::lowest && wanted <= Pitch::highest));
            if (key)
                CHECK(key->pitch.value() == wanted);
        }

    KeytarRig rig;
    find(rig.area, "Octave down").onClick();
    CHECK(rig.written(47) == ""); // One semitone below C-0.
    CHECK(rig.cursor() == "1:1");
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK(rig.written(48) == "C-0");
    while (find(rig.area, "Octave up").isEnabled())
        find(rig.area, "Octave up").onClick();
    CHECK(rig.written(89) == "C-7");
    CHECK(rig.written(91) == "");
    CHECK(rig.cursor() == "1:3");
}

TEST_CASE("a held MIDI key ends the note that it began, also after another octave, other keys or a pulled cable")
{
    const std::vector<std::function<void(KeytarRig&)>> changes{
        [](KeytarRig& rig) { find(rig.area, "Octave up").onClick(); },
        [](KeytarRig& rig) { swapKeys(rig); },
        [](KeytarRig& rig) {
            find(rig.area, "Octave up").onClick();
            swapKeys(rig);
            swapKeys(rig);
        },
        [](KeytarRig& rig) { rig.midi.unplug("Keyboard A"); }};
    for (std::size_t change = 0; change < changes.size(); ++change)
        for (const bool isWriting : {false, true}) {
            CAPTURE(change);
            CAPTURE(isWriting);
            KeytarRig rig;
            rig.app.workspace.setWriting(isWriting);
            rig.hit(55);
            rig.hit(49);
            REQUIRE(rig.tracksHeard() == "1 2");
            changes.at(change)(rig);
            CHECK(rig.tracksHeard() == (change == 0 ? "1 2" : ""));
            if (change != 3)
                for (const int number : {49, 55})
                    rig.letGoOfKey(number);
            CHECK(rig.tracksHeard() == "");
            CHECK(rig.keysDown() == "");
            CHECK(rig.notesWritten() == (isWriting ? 2 : 0));
            if (isWriting)
                CHECK(rig.slotsOn(1) == "E-1 F-1 - -");
            rig.hitOnB(48); // Nothing is left that would keep the next note from the cursor's track.
            CHECK(rig.tracksHeard() == "1");
        }
}

TEST_CASE("after Keytar is switched, the next hit of a MIDI key plays what is on the screen by then")
{
    MidiRig rig;
    rig.hit(55);
    CHECK(rig.keysDown() == "G-1");
    swapKeys(rig);
    CHECK(rig.keysDown() == "");
    rig.letGoOfKey(55);
    rig.hit(55);
    CHECK(rig.keysDown() == "E-1");
    rig.letGoOfKey(55);
    swapKeys(rig);
    rig.hit(55);
    CHECK(rig.keysDown() == "G-1");
}

TEST_CASE("a MIDI key turns the key green that it plays, or the same note in the other row when only that is in view")
{
    KeytarRig rig;
    rig.app.workspace.setWriting(false);
    const Key f(Pitch(53)), fInTopRow(Pitch(53), KeyRow::top);
    rig.hit(57);
    CHECK(rig.isGreen(f));
    CHECK_FALSE(rig.isGreen(fInTopRow));
    rig.hit(49); // The same note.
    CHECK(rig.isGreen(f));
    CHECK(rig.isGreen(fInTopRow));
    CHECK(rig.tracksHeard() == "1");
    rig.letGoOfKey(57);
    CHECK_FALSE(rig.isGreen(f));
    CHECK(rig.isGreen(fInTopRow));
    CHECK(rig.tracksHeard() == "1");
    rig.letGoOfKey(49);
    CHECK(rig.tracksHeard() == "");

    rig.hit(89); // The last bottom key in view is B-2, and this one comes after it.
    CHECK(rig.isGreen(Key(Pitch(72), KeyRow::top)));
    rig.letGoOfKey(89);
    rig.hit(46); // The first top key in view is E-1, and this one comes before it.
    CHECK(rig.isGreen(Key(Pitch(51))));
}

TEST_CASE("after another octave, a held key is green where its note is in view, and in its own row when that is back")
{
    struct Example {
        int number;
        Key plays;
        const char* there;
        const char* back;
    };
    const Key inBottomRow(Pitch(60)), inTopRow(Pitch(60), KeyRow::top);
    for (const bool isMidi : {true, false})
        for (const auto& [number, plays, there, back] :
             {Example{61, inTopRow, "Octave up", "Octave down"}, {69, inBottomRow, "Octave down", "Octave up"}}) {
            CAPTURE(isMidi);
            CAPTURE(number);
            KeytarRig rig;
            rig.app.workspace.setWriting(false);
            const Key other = plays == inTopRow ? inBottomRow : inTopRow;
            if (isMidi)
                rig.hit(number);
            else
                rig.keys().touch(1, plays);
            REQUIRE(rig.isGreen(plays));
            REQUIRE_FALSE(rig.isGreen(other));
            find(rig.area, there).onClick();
            CHECK(rig.isGreen(other));
            CHECK(rig.tracksHeard() == "1");
            find(rig.area, back).onClick();
            CHECK(rig.isGreen(plays));
            CHECK_FALSE(rig.isGreen(other));
            find(rig.area, there).onClick();
            if (isMidi)
                rig.letGoOfKey(number);
            else
                rig.lift(1);
            CHECK(rig.keysDown() == "");
            CHECK(rig.tracksHeard() == "");
        }
}

TEST_CASE("two MIDI keys with the same note write what two fingers on the two rows write, whichever goes up first")
{
    const Key f(Pitch(53)), fInTopRow(Pitch(53), KeyRow::top);
    for (const bool secondGoesFirst : {false, true}) {
        CAPTURE(secondGoesFirst);
        KeytarRig byMidi, byFingers;
        byMidi.hit(57, Velocity::highest);
        byFingers.keys().touch(1, f);
        byMidi.hit(49, Velocity::highest);
        byFingers.keys().touch(2, fInTopRow);
        CHECK(byMidi.slotsOn(1) == "F-1 - - -");
        CHECK(byMidi.app.editor.song() == byFingers.app.editor.song());

        byMidi.letGoOfKey(secondGoesFirst ? 49 : 57);
        byFingers.lift(secondGoesFirst ? 2 : 1);
        CHECK(byMidi.tracksHeard() == "1");
        CHECK(byFingers.tracksHeard() == "1");
        CHECK(byMidi.cursor() == byFingers.cursor());

        byMidi.letGoOfKey(secondGoesFirst ? 57 : 49);
        byFingers.lift(secondGoesFirst ? 1 : 2);
        CHECK(byMidi.tracksHeard() == "");
        CHECK(byMidi.cursor() == "1:2");
        CHECK(byFingers.cursor() == "1:2");
        CHECK(byMidi.app.editor.song() == byFingers.app.editor.song());
        CHECK(byMidi.undoAll() == 1);
    }
}

TEST_CASE("on the Keytar, a MIDI key, a letter and the mouse write one chord together")
{
    KeytarRig rig;
    rig.hit(48);
    rig.press('B');
    rig.mouseOn(55);
    CHECK(rig.slotsOn(1) == "C-1 E-1 G-1 -");
    CHECK(rig.keysDown() == "C-1 E-1 G-1");
    CHECK(rig.tracksHeard() == "1 2 3");
    rig.letGoOfKey(48);
    CHECK(rig.tracksHeard() == "2 3");
    rig.letGoOf('B');
    rig.mouseUp();
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.cursor() == "1:2");
    CHECK(rig.undoAll() == 1);
}

TEST_CASE("on the Keytar, each note has the velocity of its own hit, and Stop note ends the whole chord")
{
    KeytarRig rig;
    rig.hit(48, 110);
    rig.hit(49, 40);
    rig.hit(55, 70);
    CHECK(rig.slotsOn(1) == "C-1 E-1 F-1 -");
    CHECK(rig.noteAt(0, 0)->velocity == Velocity(110));
    CHECK(rig.noteAt(1, 0)->velocity == Velocity(70));
    CHECK(rig.noteAt(2, 0)->velocity == Velocity(40));
    for (const int number : {48, 49, 55})
        rig.letGoOfKey(number);
    CHECK(rig.cursor() == "1:2");
    rig.app.workspace.enterStop();
    CHECK(rig.slotsOn(2) == "stop stop stop -");
}

TEST_CASE("Scale only keeps held letters and MIDI notes until each is released")
{
    KeytarRig rig;
    rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::minor});
    find(rig.area, "Scale only").onClick();
    rig.press('X');
    rig.hit(51);
    CHECK(rig.slotsOn(1) == "D-1 G-1 - -");
    rig.app.toggles.setRootAndScale({.root = 1, .scale = Scale::major});
    find(rig.area, "Octave up").onClick();
    find(rig.area, "Scale only").onClick();
    CHECK(rig.tracksHeard() == "1 2");
    rig.letGoOf('X');
    CHECK(rig.tracksHeard() == "2");
    rig.letGoOfKey(51);
    CHECK(rig.tracksHeard() == "");
    CHECK(rig.cursor() == "1:2");
}
