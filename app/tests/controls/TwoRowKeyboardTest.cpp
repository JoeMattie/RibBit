#include "Checks.h"
#include "TwoRowRig.h"

#include "keyboard/TwoRowLayout.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// The key at a point of an area with wide keys of 100 units and narrow ones of 60 by 56, in the view from C-2.
juce::String keyAt(float x, float y)
{
    const auto key = TwoRowLayout().keyAt({x, y}, Pitch(60), {2500, 100});
    return key ? piano::nameOf(key->pitch) + (key->row == KeyRow::top ? " top" : " bottom") : juce::String("none");
}

} // namespace

TEST_CASE("each of the two rows has every semitone, and a top key is 5 above the key to its left and 4 above the other")
{
    TwoRowRig rig;
    click(rig.area, "Octave up");
    CHECK(rig.bottomRow() == "B-1 C-2 C#2 D-2 D#2 E-2 F-2 F#2 G-2 G#2 A-2 A#2 B-2 "
                             "C-3 C#3 D-3 D#3 E-3 F-3 F#3 G-3 G#3 A-3 A#3 B-3");
    CHECK(rig.topRow() == "E-2 F-2 F#2 G-2 G#2 A-2 A#2 B-2 C-3 C#3 D-3 D#3 "
                          "E-3 F-3 F#3 G-3 G#3 A-3 A#3 B-3 C-4 C#4 D-4 D#4");
}

TEST_CASE("below C-0 there is no key, and nothing happens in its place")
{
    TwoRowRig rig;
    rig.clickUntilItStops("Octave down");
    CHECK(rig.bottomRow() == "none C-0 C#0 D-0 D#0 E-0 F-0 F#0 G-0 G#0 A-0 A#0 B-0 "
                             "C-1 C#1 D-1 D#1 E-1 F-1 F#1 G-1 G#1 A-1 A#1 B-1");
    CHECK(rig.topRow() == "E-0 F-0 F#0 G-0 G#0 A-0 A#0 B-0 C-1 C#1 D-1 D#1 "
                          "E-1 F-1 F#1 G-1 G#1 A-1 A#1 B-1 C-2 C#2 D-2 D#2");
    CHECK(rig.range().getDescription() == "C-0 to D#2");
}

TEST_CASE("above C-7 there is no key in the top row, so the wide keys there are free up to their upper edge")
{
    TwoRowRig rig;
    rig.clickUntilItStops("Octave up");
    CHECK(rig.bottomRow() == "B-4 C-5 C#5 D-5 D#5 E-5 F-5 F#5 G-5 G#5 A-5 A#5 B-5 "
                             "C-6 C#6 D-6 D#6 E-6 F-6 F#6 G-6 G#6 A-6 A#6 B-6");
    CHECK(rig.topRow(21) == "E-5 F-5 F#5 G-5 G#5 A-5 A#5 B-5 C-6 C#6 D-6 D#6 "
                            "E-6 F-6 F#6 G-6 G#6 A-6 A#6 B-6 C-7");
    juce::StringArray notes; // On both sides of the lines where a top key would be.
    for (int place = 21; place < 24; ++place)
        for (const float side : {-5.0f, 5.0f})
            notes.add(rig.clickWrites(rig.onTopKey(place).translated(side, 0)));
    CHECK(notes.joinIntoString(" ") == "G#6 A-6 A-6 A#6 A#6 B-6");
    CHECK(rig.range().getDescription() == "B-4 to C-7");
}

TEST_CASE("on the border between two keys, the right one counts")
{
    CHECK(keyAt(0, 99) == "B-1 bottom");
    CHECK(keyAt(99.9f, 99) == "B-1 bottom");
    CHECK(keyAt(100, 99) == "C-2 bottom");
    CHECK(keyAt(199.9f, 99) == "C-2 bottom");
    CHECK(keyAt(200, 99) == "C#2 bottom");
    CHECK(keyAt(2499.9f, 99) == "B-3 bottom");

    // The top key on the line between B-1 and C-2 reaches from 70 to 130.
    CHECK(keyAt(69.9f, 0) == "B-1 bottom");
    CHECK(keyAt(70, 0) == "E-2 top");
    CHECK(keyAt(100, 0) == "E-2 top");
    CHECK(keyAt(129.9f, 0) == "E-2 top");
    CHECK(keyAt(130, 0) == "C-2 bottom");
    CHECK(keyAt(169.9f, 0) == "C-2 bottom");
    CHECK(keyAt(170, 0) == "F-2 top");
    CHECK(keyAt(2430, 0) == "B-3 bottom"); // Right of the last top key.

    // Its lower edge.
    CHECK(keyAt(99, 55.9f) == "E-2 top");
    CHECK(keyAt(99, 56) == "B-1 bottom");
    CHECK(keyAt(100, 56) == "C-2 bottom");

    CHECK(keyAt(-0.1f, 50) == "none");
    CHECK(keyAt(2500, 50) == "none");
    CHECK(keyAt(100, -0.1f) == "none");
    CHECK(keyAt(100, 100) == "none");
}

TEST_CASE("a key of the two rows writes at the cursor and sounds until it is let go")
{
    TwoRowRig rig;
    rig.press(rig.onTopKey(0));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(52)); // E-1, over the left edge of C-1.
    rig.runSteps(8);
    CHECK(rig.run(1000) > silent);
    rig.release(rig.onTopKey(0));
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("only the pressed key goes down, not the one with the same note in the other row")
{
    TwoRowRig rig;
    const auto colourOf = [&](juce::Point<float> place) {
        return rig.keys().createComponentSnapshot(rig.keys().getLocalBounds()).getPixelAt(juce::roundToInt(place.x), 5);
    };
    const auto pressed = rig.onTopKey(0); // E-1
    const auto twin = rig.onBottomKey(5); // E-1 too
    const auto before = colourOf(twin);
    rig.press(pressed);
    CHECK(colourOf(pressed) == look::colour::active);
    CHECK(colourOf(twin) == before);
    rig.release(pressed);
    CHECK(colourOf(pressed) != look::colour::active);
}

TEST_CASE("a gold circle marks every C in both rows, and stays where it is when the letters appear")
{
    TwoRowRig rig;
    // The height of the gold on the middle line of a key, or nothing.
    const auto goldOn = [&](juce::Point<float> key, int from, int to) {
        const auto image = rig.keys().createComponentSnapshot(rig.keys().getLocalBounds());
        juce::Range<int> gold;
        for (int y = from; y < to; ++y)
            if (image.getPixelAt(juce::roundToInt(key.x), y) == look::colour::goldOfC)
                gold = gold.isEmpty() ? juce::Range<int>(y, y + 1) : gold.getUnionWith(juce::Range<int>(y, y + 1));
        return gold;
    };
    const int height = rig.keys().getHeight();
    const int middle = height / 2 + 6; // Between the circles of the two rows.
    for (const char* button : {"Octave up", "Octave down"}) {
        rig.clickUntilItStops(button);
        CAPTURE(rig.range().getDescription());
        for (const bool hasLetters : {false, true}) {
            CAPTURE(hasLetters);
            rig.app.toggles.setComputerKeysPlayNotes(hasLetters);
            const auto bottom = goldOn(rig.onBottomKey(1), 0, height);
            const auto top = goldOn(rig.onTopKey(8), 0, height);
            CHECK(bottom.getLength() >= 8);
            CHECK(bottom.getStart() > middle);
            CHECK(top.getLength() >= 8);
            CHECK(top.getEnd() < middle);
            for (int place = 0; place < 25; ++place) {
                CAPTURE(place);
                const bool isC = place == 1 || place == 13;
                CHECK(goldOn(rig.onBottomKey(place), middle, height) == (isC ? bottom : juce::Range<int>()));
            }
            for (int place = 0; place < 24; ++place) {
                CAPTURE(place);
                const bool isC = place == 8 || place == 20;
                CHECK(goldOn(rig.onTopKey(place), 0, middle) == (isC ? top : juce::Range<int>()));
            }
        }
        rig.app.toggles.setComputerKeysPlayNotes(false);
    }
}

TEST_CASE("the octave buttons move the two rows by whole octaves and stop at both ends")
{
    TwoRowRig rig;
    CHECK(rig.range().getDescription() == "B-0 to D#3");
    click(rig.area, "Octave up");
    CHECK(rig.range().getDescription() == "B-1 to D#4");
    rig.clickUntilItStops("Octave up");
    CHECK(rig.range().getDescription() == "B-4 to C-7");
    click(rig.area, "Octave down");
    CHECK(rig.range().getDescription() == "B-3 to D#6");
    rig.clickUntilItStops("Octave down");
    CHECK(rig.range().getDescription() == "C-0 to D#2");
    click(rig.area, "Octave up");
    CHECK(rig.range().getDescription() == "B-0 to D#3");
}

TEST_CASE("the overview reaches every octave of the two rows, always from a C on")
{
    TwoRowRig rig;
    juce::StringArray views;
    for (int x = 0; x < rig.range().getWidth(); x += 4)
        views.addIfNotAlreadyThere(rig.clickOverview({static_cast<float>(x), 30}));
    CHECK(views.joinIntoString(", ") == "C-0 to D#2, B-0 to D#3, B-1 to D#4, B-2 to D#5, B-3 to D#6, B-4 to C-7");
}

TEST_CASE("swapping the piano and the two rows lets go of every held key")
{
    for (const bool startsWithTwoRows : {false, true}) {
        CAPTURE(startsWithTwoRows);
        KeyboardRig rig;
        rig.app.toggles.set(Toggle::twoRowKeyboard, startsWithTwoRows);
        rig.app.toggles.setComputerKeysPlayNotes(true);
        auto& keys = find<Piano>(rig.area, startsWithTwoRows ? "Two rows of keys" : "Piano keys");

        keys.touch(0, Pitch(60));
        rig.type('z');
        rig.runSteps(4);
        REQUIRE(rig.run(1000) > silent);
        rig.app.toggles.set(Toggle::twoRowKeyboard, !startsWithTwoRows);
        rig.runSteps(1);
        CHECK(rig.run(1000) < silent);

        // The finger comes up later, and must not end what is played since.
        keys.touch(1, Pitch(64));
        rig.letGo();
        keys.lift(0);
        rig.runSteps(4);
        CHECK(rig.run(1000) > silent);
        keys.touch(1, std::nullopt);
        rig.runSteps(1);
        CHECK(rig.run(1000) < silent);
    }
}

TEST_CASE("after a swap, about the same octave is in view")
{
    KeyboardRig rig;
    const auto swap = [&] {
        rig.app.toggles.set(Toggle::twoRowKeyboard, !rig.app.toggles.isOn(Toggle::twoRowKeyboard));
        return rig.range().getDescription();
    };
    REQUIRE(rig.range().getDescription() == "C-1 to B-2");
    CHECK(swap() == "B-0 to D#3");
    CHECK(swap() == "C-1 to B-2");

    click(rig.area, "Octave up");
    CHECK(swap() == "B-1 to D#4");
    CHECK(swap() == "C-2 to B-3");

    // A piano that starts between two Cs.
    rig.piano().showFrom(65);
    CHECK(swap() == "B-1 to D#4");
    CHECK(swap() == "C-2 to B-3");

    while (find(rig.area, "Octave up").isEnabled())
        click(rig.area, "Octave up");
    REQUIRE(rig.range().getDescription() == "D-5 to C-7");
    CHECK(swap() == "B-4 to C-7");
    CHECK(swap() == "C-5 to B-6");
}

TEST_CASE("a key held in the two rows goes on through a change of octave, and ends when it is let go")
{
    TwoRowRig rig;
    rig.press(rig.onBottomKey(1));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
    click(rig.area, "Octave up");
    rig.runSteps(4);
    CHECK(rig.run(1000) > silent);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
    rig.release(rig.onBottomKey(1));
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);
    CHECK(rig.clickWrites(rig.onBottomKey(1)) == "C-2");
}

TEST_CASE("the two rows are there again after a restart")
{
    const auto file = juce::File::createTempFile(".settings");
    const auto open = [&] { return std::make_unique<juce::PropertiesFile>(file, juce::PropertiesFile::Options{}); };
    {
        KeyboardRig rig(open());
        CHECK(rig.range().getDescription() == "C-1 to B-2");
        rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    }
    {
        KeyboardRig rig(open());
        CHECK(rig.range().getDescription() == "B-0 to D#3");
        find<Piano>(rig.area, "Two rows of keys");
    }
    file.deleteFile();
}

TEST_CASE("the keyboard's buttons do not change with the two rows")
{
    TwoRowRig rig;
    checkButtons(rig.area);
}

TEST_CASE("Scale only maps the overview and both rows to the same notes even without a C")
{
    TwoRowLayout layout;
    layout.setScale({.root = 2, .scale = Scale::major}, true);
    const Pitch start(48);
    CHECK(layout.pitchOfWideKey(0) == Pitch(37));
    CHECK(layout.pitchOfWideKey(layout.wideKeyOf(Pitch(120))) == Pitch(119));
    CHECK(layout.noteAt(KeyRow::bottom, 0, start) == Pitch(49));
    CHECK(layout.noteAt(KeyRow::top, 0, start) == Pitch(54));
    CHECK(layout.noteAt(KeyRow::bottom, 7, start) == Pitch(61));
    CHECK(layout.noteAt(KeyRow::top, 7, start) == Pitch(66));

    layout.setScale({.root = 0, .scale = Scale::seventh}, true);
    CHECK(layout.noteAt(KeyRow::bottom, 4, start) == Pitch(60));
    CHECK(layout.noteAt(KeyRow::top, 4, start) == Pitch(67));
    layout.setScale({.scale = Scale::off}, true);
    CHECK(layout.noteAt(KeyRow::bottom, 1, start) == Pitch(49));
    CHECK(layout.noteAt(KeyRow::top, 1, start) == Pitch(54));
}

TEST_CASE("Scale only fills the left edge when there is no lower octave")
{
    TwoRowLayout layout;
    layout.setScale({.root = 2, .scale = Scale::major}, true);
    const Pitch lowest(Pitch::lowest);
    CHECK(layout.keyAt({1, 90}, lowest, {1500, 100}) == Key(Pitch(37)));
    CHECK(layout.keyAt({100, 10}, lowest, {1500, 100}) == Key(Pitch(42), KeyRow::top));
    CHECK(layout.wideKeysInView(lowest).highest == Pitch(61));
}

TEST_CASE("Scale only packs both Keytar rows and follows the root and octave")
{
    TwoRowRig rig;
    rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::minor});
    click(rig.area, "Scale only");
    const float width = static_cast<float>(rig.keys().getWidth()) / 15;
    const auto row = [&](bool top) {
        juce::StringArray notes;
        for (int i = 0; i < (top ? 14 : 15); ++i)
            notes.add(rig.clickWrites({(static_cast<float>(i) + (top ? 1.0f : 0.5f)) * width,
                                       top ? 10.0f : rig.onBottomKey(0).y}));
        return notes.joinIntoString(" ");
    };
    CHECK(row(false) == "A#0 C-1 D-1 E-1 F-1 G-1 A-1 A#1 C-2 D-2 E-2 F-2 G-2 A-2 A#2");
    CHECK(row(true) == "E-1 F-1 G-1 A-1 A#1 C-2 D-2 E-2 F-2 G-2 A-2 A#2 C-3 D-3");
    CHECK(rig.range().getDescription() == "A#0 to D-3");
    rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::major});
    click(rig.area, "Octave up");
    CHECK(row(false) == "B-1 C#2 D-2 E-2 F#2 G-2 A-2 B-2 C#3 D-3 E-3 F#3 G-3 A-3 B-3");
    rig.app.toggles.setRootAndScale({.root = 0, .scale = Scale::major});
    CHECK(row(true) == "E-2 F-2 G-2 A-2 B-2 C-3 D-3 E-3 F-3 G-3 A-3 B-3 C-4 D-4");
    click(rig.area, "Scale only");
    CHECK(rig.clickWrites(rig.onBottomKey(2)) == "C#2");
    CHECK(rig.clickWrites(rig.onTopKey(2)) == "F#2");
    CHECK(rig.range().getDescription() == "B-1 to D#4");
}

TEST_CASE("Scale only leaves a held accidental sounding until release")
{
    TwoRowRig rig;
    rig.press(rig.onBottomKey(2));
    click(rig.area, "Scale only");
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(49));
    rig.runSteps(2);
    CHECK(rig.run(1000) > silent);
    rig.release(rig.onBottomKey(2));
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);
}
