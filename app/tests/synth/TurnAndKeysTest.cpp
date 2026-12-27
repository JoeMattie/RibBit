// Turns of a control while somebody plays chords and melodies, with Write on and off.

#include "SynthRig.h"

#include <chrono>
#include <cmath>
#include <functional>
#include <random>

using namespace iconsequence;
using test::Pointer;

namespace {

constexpr int untilTurnEnds = 400; // Milliseconds. A turn by wheel or keys ends after 300.

/// The synth page, and keys that write from the first slot on. The cursor moves on after each note or chord.
struct KeysRig : test::SynthRig {
    explicit KeysRig(bool isWriting = true) : SynthRig(controlTable(), builtInPresets())
    {
        openPage();
        app.workspace.setWriting(isWriting);
        app.toggles.set(Toggle::moveCursorAfterNote, true);
    }

    Press down(int pitch) { return app.workspace.pressKey(Pitch{pitch}); }
    void up(Press key) { app.workspace.letGo(key); }
    void after(int milliseconds) { clock += std::chrono::milliseconds{milliseconds}; }

    void wheel(std::string_view id, float notches) { Pointer{*tile(id)}.turnWheel(notches); }
    double width() const { return valueOf("width"); }

    /// The pitches on the four tracks of the first row, or 0 where there is no note.
    std::array<int, tracksInPattern> notesOn(int step) const
    {
        std::array<int, tracksInPattern> pitches{};
        for (int track = 0; track < tracksInPattern; ++track)
            if (const auto* note = noteAt(track, step))
                pitches[static_cast<std::size_t>(track)] = note->pitch.value();
        return pitches;
    }

    std::vector<float> record(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames));
        std::vector<float> right(left.size());
        app.engine.process(left.data(), right.data(), frames);
        return left;
    }

    /// The highest sample of each track in the first row, from now on.
    std::array<float, tracksInPattern> peaks()
    {
        run(4800); // Until a new setting has come in.
        app.engine.takeLevels();
        run(4800);
        const auto levels = app.engine.takeLevels();
        std::array<float, tracksInPattern> highest{};
        std::copy_n(levels.tracks.begin(), highest.size(), highest.begin());
        return highest;
    }
};

using Notes = std::array<int, tracksInPattern>;
constexpr int c = 48;
constexpr int d = 50;
constexpr int e = 52;
constexpr int g = 55;
constexpr int b = 59;

/// Width stands at its highest, so none of these changes anything.
struct Movement {
    std::string_view name;
    std::function<void(KeysRig&)> happens;
};
const std::vector<Movement> withoutChange{
    {"a notch of the wheel past the end", [](KeysRig& rig) { rig.wheel("width", 1); }},
    {"a small part of a notch", [](KeysRig& rig) { Pointer{*rig.tile("width")}.turnWheelBy(-0.01f); }},
    {"an arrow key past the end",
     [](KeysRig& rig) { CHECK(rig.tile("width")->keyPressed(juce::KeyPress{juce::KeyPress::upKey})); }},
    {"a drag past the end",
     [](KeysRig& rig) {
         Pointer finger{*rig.tile("width")};
         finger.press();
         finger.moveBy(30, 0);
         finger.release();
     }},
    {"a drag of a part of a step",
     [](KeysRig& rig) {
         Pointer finger{*rig.tile("tune")};
         finger.press();
         finger.moveBy(4, 3);
         finger.release();
     }},
    {"a notch, and the turn has ended by itself", [](KeysRig& rig) {
         rig.wheel("width", 1);
         test::wait(untilTurnEnds);
     }}};

} // namespace

TEST_CASE("a turn that changes nothing lets a chord go on")
{
    for (const auto& [name, happens] : withoutChange) {
        CAPTURE(name);
        KeysRig rig;
        const auto song = rig.app.editor.snapshot();
        const auto first = rig.down(c);
        happens(rig);
        CHECK(rig.app.workspace.hasOpenChord());
        const auto second = rig.down(e);
        CHECK(rig.notesOn(0) == Notes{c, e});
        happens(rig);
        rig.up(first);
        rig.up(second);
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1}); // Or the next note would replace this one.
        test::wait(untilTurnEnds);
        CHECK_FALSE(rig.app.workspace.hasOpenUndoGroup());
        rig.app.workspace.undo();
        CHECK(*rig.app.editor.snapshot() == *song);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("a turn that changes nothing does not put the next note of a melody over the one before")
{
    for (const auto& [name, happens] : withoutChange) {
        CAPTURE(name);
        KeysRig rig;
        const auto first = rig.down(c);
        happens(rig);
        rig.after(400);
        const auto second = rig.down(d);
        rig.after(50);
        rig.up(first);
        CHECK(rig.notesOn(0) == Notes{c});
        CHECK(rig.notesOn(1) == Notes{d});
        rig.after(400);
        rig.up(second);
        CHECK(test::undoStepsIn(rig.app.editor) == 2);
    }
}

TEST_CASE("a turn goes on where it was when a key joins the chord or goes up")
{
    KeysRig rig;
    Pointer wheel{*rig.tile("width")};
    const auto first = rig.down(c);
    wheel.turnWheelBy(-0.05f); // Parts of one step.
    const auto second = rig.down(e);
    wheel.turnWheelBy(-0.05f);
    rig.up(first);
    rig.up(second);
    CHECK(rig.width() == 50);
    wheel.turnWheelBy(-0.1f);
    CHECK(rig.width() == 49);
    CHECK(rig.notesOn(0) == Notes{c, e});
    CHECK(test::undoStepsIn(rig.app.editor) == 2);
}

TEST_CASE("the first change of a control ends the chord, and each of the two is one Undo step")
{
    for (const auto movesFirst : {false, true}) {
        CAPTURE(movesFirst);
        KeysRig rig;
        const auto before = rig.app.editor.snapshot();
        const auto first = rig.down(c);
        const auto second = rig.down(e);
        const auto withChord = rig.app.editor.snapshot();
        if (movesFirst)
            rig.wheel("width", 1);
        REQUIRE(rig.app.workspace.hasOpenChord());
        for (const auto expected : {49, 48, 47}) {
            rig.wheel("width", -1);
            CHECK(rig.width() == expected);
        }
        CHECK_FALSE(rig.app.workspace.hasOpenChord());
        CHECK(rig.notesOn(0) == Notes{c, e});
        const auto withWidth = rig.app.editor.snapshot();

        SUBCASE("the keys go up, and the cursor stays as after any other edit")
        {
            rig.up(first);
            rig.up(second);
            CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
        }
        SUBCASE("another key begins a new chord")
        {
            rig.down(g);
            CHECK(rig.notesOn(0) == Notes{g, e});
            rig.app.workspace.undo();
        }
        SUBCASE("the turn has ended by itself")
        {
            test::wait(untilTurnEnds);
        }
        CHECK(*rig.app.editor.snapshot() == *withWidth);
        rig.app.workspace.undo();
        CHECK(*rig.app.editor.snapshot() == *withChord);
        rig.app.workspace.undo();
        CHECK(*rig.app.editor.snapshot() == *before);
        CHECK_FALSE(rig.app.editor.canUndo());
        rig.app.workspace.redo();
        CHECK(*rig.app.editor.snapshot() == *withChord);
        rig.app.workspace.redo();
        CHECK(*rig.app.editor.snapshot() == *withWidth);
    }
}

TEST_CASE("a key that still waits is in the chord before the control changes")
{
    KeysRig rig;
    rig.down(c);
    rig.after(60);
    rig.down(e);
    REQUIRE(rig.app.workspace.hasWaitingKeys());
    rig.wheel("width", 1);
    CHECK(rig.app.workspace.hasWaitingKeys()); // It can still turn out to be the next note.
    CHECK(rig.notesOn(0) == Notes{c});
    rig.wheel("width", -1);
    CHECK_FALSE(rig.app.workspace.hasWaitingKeys());
    CHECK(rig.notesOn(0) == Notes{c, e});
    CHECK(rig.width() == 49);
    rig.app.workspace.undo();
    CHECK(rig.notesOn(0) == Notes{c, e});
    CHECK(rig.width() == 50);
    rig.app.workspace.undo();
    CHECK(rig.notesOn(0) == Notes{});
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("Undo while keys are held and a finger still turns takes back the turn, then the chord")
{
    KeysRig rig;
    rig.down(c);
    rig.down(e);
    Pointer finger{*rig.tile("width")};
    finger.press();
    finger.moveBy(-10, 0);
    REQUIRE(rig.width() == 48);
    rig.app.workspace.undo();
    CHECK(rig.width() == 50);
    CHECK(rig.notesOn(0) == Notes{c, e});
    finger.moveBy(-5, 0); // The finger goes on, as a new turn.
    CHECK(rig.width() == 49);
    rig.app.workspace.undo();
    rig.app.workspace.undo();
    CHECK(rig.width() == 50);
    CHECK(rig.notesOn(0) == Notes{});
    finger.release();
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.app.workspace.redo();
    CHECK(rig.notesOn(0) == Notes{c, e});
    rig.app.workspace.redo();
    CHECK(rig.width() == 49);
}

TEST_CASE("with Write off, keys go down and up in the middle of a turn, and it stays one Undo step")
{
    KeysRig rig(false);
    std::vector<Press> keys;
    for (const auto pitch : {c, e, g, b}) {
        rig.after(60);
        keys.push_back(rig.down(pitch));
        rig.wheel("width", -1);
    }
    for (const auto key : keys) {
        rig.up(key);
        rig.wheel("width", -1);
    }
    CHECK(rig.width() == 42);
    rig.app.workspace.undo();
    CHECK(rig.width() == 50);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("every held note of a chord follows Width, with Write on and off")
{
    for (const auto isWriting : {false, true}) {
        CAPTURE(isWriting);
        KeysRig rig(isWriting);
        for (const auto pitch : {c, e, g, b})
            rig.down(pitch);
        const auto wide = rig.peaks();
        rig.wheel("width", -47);
        REQUIRE(rig.width() == 5);
        const auto narrow = rig.peaks();
        rig.app.workspace.undo();
        const auto again = rig.peaks();
        for (std::size_t track = 0; track < wide.size(); ++track) {
            CAPTURE(track);
            CAPTURE(wide[track]);
            CAPTURE(narrow[track]);
            CHECK(wide[track] > 0.01f);
            CHECK(narrow[track] > 1.5f * wide[track]); // A narrow pulse is higher, at less power.
            CHECK(again[track] == doctest::Approx(wide[track]).epsilon(0.02));
        }
    }
}

TEST_CASE("a chord on keys sounds the same as in the song, at a Width of its own")
{
    for (const auto width : {50.0, 30.0, 7.25}) {
        CAPTURE(width);
        const auto played = [width](bool byKeys) {
            KeysRig rig;
            rig.instrument.set(*std::ranges::find(controlTable(), "width", &ControlInfo::id), width);
            std::vector<Press> keys;
            for (const auto pitch : {c, e, g, b})
                keys.push_back(rig.down(pitch));
            if (byKeys)
                return rig.record(KeysRig::framesPerStep);
            for (const auto key : keys)
                rig.up(key);
            while (rig.isStillSounding()) {
            }
            rig.app.workspace.togglePlay();
            return rig.record(KeysRig::framesPerStep);
        };
        const auto keys = played(true);
        CHECK(*std::ranges::max_element(keys) > 0.01f);
        CHECK(keys == played(false));
    }
}

TEST_CASE("random keys, turns and Undo: a step of Undo has notes or a control, never both, and nothing stays open")
{
    for (unsigned seed = 0; seed < 40; ++seed) {
        CAPTURE(seed);
        std::mt19937 dice(seed);
        const auto pick = [&dice](int count) { return static_cast<int>(dice() % static_cast<unsigned>(count)); };
        KeysRig rig;
        const auto start = rig.app.editor.snapshot();
        std::vector<Press> held;
        Pointer finger{*rig.tile("width")};
        std::string log;
        for (int action = 0; action < 80; ++action) {
            const auto before = rig.app.editor.snapshot();
            const auto hadChord = rig.app.workspace.hasOpenChord();
            const auto hadWaiting = rig.app.workspace.hasWaitingKeys();
            const auto what = pick(10);
            log += " " + std::to_string(what);
            CAPTURE(log);
            rig.after(std::array{0, 10, 60, 120, 300}[static_cast<std::size_t>(pick(5))]);
            if (what < 3) {
                if (const auto key = rig.down(c + pick(12)); key != Press::none)
                    held.push_back(key);
            } else if (what < 5) {
                if (!held.empty()) {
                    const auto key = held.begin() + pick(static_cast<int>(held.size()));
                    rig.up(*key);
                    held.erase(key);
                }
            } else if (what < 9) {
                if (what == 5)
                    rig.wheel("width", static_cast<float>(pick(5) - 2));
                else if (what == 6)
                    rig.wheel("cutoff", static_cast<float>(pick(3) - 1));
                else if (what == 7)
                    Pointer{*rig.tile("width")}.turnWheelBy(0.03f * static_cast<float>(pick(3) - 1));
                else {
                    finger.press();
                    finger.moveBy(static_cast<float>(pick(41) - 20), 0);
                    if (pick(2) == 0)
                        finger.release();
                }
                if (rig.app.editor.snapshot() == before) {
                    CHECK(rig.app.workspace.hasOpenChord() == hadChord);
                    CHECK(rig.app.workspace.hasWaitingKeys() == hadWaiting);
                }
            } else if (pick(3) > 0) {
                rig.app.workspace.undo();
            } else {
                rig.app.workspace.redo();
            }
        }
        CAPTURE(log);
        finger.release();
        for (const auto key : held)
            rig.up(key);
        rig.page.reset(); // Ends every turn.
        CHECK_FALSE(rig.app.workspace.hasOpenUndoGroup());
        CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());

        while (rig.app.editor.canRedo())
            rig.app.workspace.redo();
        const auto end = rig.app.editor.snapshot();
        while (rig.app.editor.canUndo()) {
            const auto later = rig.app.editor.snapshot();
            rig.app.workspace.undo();
            const auto earlier = rig.app.editor.snapshot();
            CHECK((later->patterns == earlier->patterns || later->instruments == earlier->instruments));
        }
        CHECK(*rig.app.editor.snapshot() == *start);
        while (rig.app.editor.canRedo())
            rig.app.workspace.redo();
        CHECK(*rig.app.editor.snapshot() == *end);
    }
}
