// Width turns with the mouse in the open synth panel while a hand plays with Write and Auto step on: on the keys of the
// screen, on the computer's keyboard and on a MIDI keyboard.

#include "../files/QuickPage.h"
#include "PretendKeyboards.h"
#include "keyboard/KeyboardArea.h"
#include "keyboard/Piano.h"
#include "shell/LastInput.h"
#include "synth/ControlTile.h"

#include <array>
#include <set>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int c = 48;
constexpr int d = 50;
constexpr int e = 52;
constexpr int g = 55;

enum class Keys { onScreen, ofComputer, midi };

struct TurningPage : QuickPage {
    explicit TurningPage(Keys keysToPlay) : played(keysToPlay)
    {
        LastInput::isAppInFront = [] { return true; };
        midi.plugIn("Keyboard A");
        model.openMidi(midi.inputs());
        app.workspace.keyClock = [this] { return now; };
        app.workspace.setWriting(true);
        app.toggles.set(Toggle::moveCursorAfterNote, true);
        app.toggles.setComputerKeysPlayNotes(true);
        keyboard().windowKeys().isKeyDown = [this](int letter) { return lettersDown.contains(letter); };
        hear(0.01);
        button("Edit").onClick();
        settle();
    }

    void down(int pitch, int velocity = 100)
    {
        if (played == Keys::onScreen)
            partOf<Piano>(page)->touch(pitch, Pitch{pitch});
        else if (played == Keys::midi)
            midi.send("Keyboard A", keyDown(pitch, velocity));
        else {
            const auto letter = letterOf(pitch);
            lettersDown.insert(letter);
            window.getPeer()->handleKeyUpOrDown(true);
            window.getPeer()->handleKeyPress(juce::KeyPress{letter, {}, static_cast<juce::juce_wchar>(letter + 32)});
        }
    }
    void up(int pitch)
    {
        if (played == Keys::onScreen)
            partOf<Piano>(page)->lift(pitch);
        else if (played == Keys::midi)
            midi.send("Keyboard A", keyUp(pitch));
        else {
            lettersDown.erase(letterOf(pitch));
            window.getPeer()->handleKeyUpOrDown(false);
        }
    }
    /// Letters go all at once, as they do when Cmd comes down on a Mac.
    void letGoOfAll(const std::vector<int>& pitches)
    {
        if (played == Keys::ofComputer) {
            lettersDown.clear();
            window.getPeer()->handleKeyUpOrDown(true);
        } else {
            for (const int pitch : pitches)
                up(pitch);
        }
    }
    bool isAnyKeyDown() { return partOf<Piano>(page)->hasHeldKeys() || app.workspace.hasHeldNoteOwners(); }
    void after(int milliseconds)
    {
        now += std::chrono::milliseconds{milliseconds};
        if (app.workspace.isPlaying())
            hear(milliseconds * 0.001);
        settle();
    }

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

    std::vector<int> notesOn(int step) const
    {
        std::vector<int> pitches;
        for (int track = 0; track < tracksInPattern; ++track)
            if (const auto* note = std::get_if<Note>(&app.workspace.shownSlot({track, step})))
                pitches.push_back(note->pitch.value());
        return pitches;
    }
    /// On a Mac, Cmd lets go of every letter, so there it is the button.
    void undo()
    {
        if (played == Keys::ofComputer)
            click(placeOf(button("Undo")));
        else
            type(juce::KeyPress{'z', command, 0});
    }
    void redo()
    {
        if (played == Keys::ofComputer)
            click(placeOf(button("Redo")));
        else
            type(juce::KeyPress{'y', command, 0});
    }
    int undoAll()
    {
        int steps = 0;
        for (; app.editor.canUndo(); ++steps)
            app.workspace.undo();
        return steps;
    }

private:
    KeyboardArea& keyboard() { return *partOf<KeyboardArea>(page); }
    static int letterOf(int pitch) { return pitch == c ? 'A' : pitch == d ? 'S' : pitch == e ? 'D' : 'G'; }

    const Keys played;
    std::set<int> lettersDown;
    WaitingKeys::Time now{std::chrono::seconds{20}};
    PretendKeyboards midi;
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

TEST_CASE("E from a MIDI key keeps its own velocity after Undo or Redo of a turn of Width")
{
    struct History {
        std::string_view name;
        int turns;
        const char* actions; // u Undo, r Redo
    };
    constexpr std::array<History, 3> histories{{
        {"Undo", 1, "u"},
        {"Undo and Redo", 1, "ur"},
        {"two turns and two Undos", 2, "uu"},
    }};
    for (const auto& history : histories) {
        CAPTURE(history.name);
        TurningPage rig{Keys::midi};
        auto& workspace = rig.app.workspace;
        workspace.setVelocity(Velocity(96));
        rig.down(c, 40);
        rig.after(300);
        for (int turn = 0; turn < history.turns; ++turn) {
            CAPTURE(turn);
            rig.turnWidth();
        }
        rig.after(300);
        for (const char action : std::string_view{history.actions})
            action == 'u' ? rig.undo() : rig.redo();
        rig.down(e, 70);
        workspace.holdTogether(); // E waits, as it came long after C.
        rig.settle();
        CHECK(rig.notesOn(0) == std::vector{c, e});
        const auto& cNote = std::get<Note>(workspace.shownSlot({0, 0}));
        const auto& eNote = std::get<Note>(workspace.shownSlot({1, 0}));
        CHECK(cNote.velocity == Velocity(40));
        CHECK(eNote.velocity == Velocity(70));
        rig.up(e);
        rig.up(c);
        rig.after(300);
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
                rig.click(rig.placeOf(rig.button("Close"))); // The panel covers the buttons.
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
        rig.click(rig.placeOf(rig.button("Close"))); // The panel covers the buttons.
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
