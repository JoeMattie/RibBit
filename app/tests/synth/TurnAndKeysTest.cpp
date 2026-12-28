// Turns of a control, and other changes that let a chord go on, while somebody plays chords and melodies, with Write on
// and off.

#include "SynthRig.h"

#include "core/edit/InstrumentCommands.h"
#include "core/edit/SongCommands.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"

#include <chrono>
#include <cmath>
#include <functional>
#include <map>
#include <random>
#include <set>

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
    /// A MIDI key brings a velocity of its own.
    Press hit(int pitch, int velocity)
    {
        return app.workspace.pressKey(Pitch{pitch}, Press::none, KeyTouch{.velocity = Velocity{velocity}});
    }
    void up(Press key) { app.workspace.letGo(key); }
    /// While the song plays, it goes on for as long.
    void after(int milliseconds)
    {
        clock += std::chrono::milliseconds{milliseconds};
        if (app.workspace.isPlaying())
            run(milliseconds * static_cast<int>(sampleRate) / 1000);
    }
    void play()
    {
        app.workspace.togglePlay();
        run(1);
        REQUIRE(app.workspace.isPlaying());
    }

    void wheel(std::string_view id, float notches) { Pointer{*tile(id)}.turnWheel(notches); }
    void drag(std::string_view id, float right)
    {
        Pointer finger{*tile(id)};
        finger.press();
        finger.moveBy(right, 0);
        finger.release();
    }
    void type(std::string_view id, const juce::String& number)
    {
        tile(id)->startTyping();
        auto& field = test::find<juce::TextEditor>(*tile(id), tile(id)->getTitle());
        field.setText(number);
        field.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        settle();
    }
    void change(const Command& command) { REQUIRE(app.workspace.change(command)); }
    int velocity() const { return app.workspace.velocity().value(); }
    void setVelocity(int velocity) { app.workspace.setVelocity(Velocity{velocity}); }
    const Song& song() const { return app.editor.song(); }
    const TrackSettings& track() const { return song().tracks[1]; } // The one that E is on in C and E.
    double width() const { return valueOf("width"); }
    void setWave(Waveform wave) { instrument.set(controlInfo(Control::waveform), static_cast<double>(wave)); }
    int cursorStep() const { return app.workspace.cursor().step; }

    /// What Save would write.
    std::string file() const
    {
        const auto text = songToText(app.editor.song(), soundRulesOf(controlTable()));
        REQUIRE(text.ok());
        return text.value();
    }

    /// The pitches on the four tracks of the first row, or 0 where there is no note.
    std::array<int, tracksInPattern> notesOn(int step) const
    {
        std::array<int, tracksInPattern> pitches{};
        for (int track = 0; track < tracksInPattern; ++track)
            if (const auto* note = noteAt(track, step))
                pitches[static_cast<std::size_t>(track)] = note->pitch.value();
        return pitches;
    }

    /// The same for their velocities.
    std::array<int, tracksInPattern> velocitiesOn(int step) const
    {
        std::array<int, tracksInPattern> velocities{};
        for (int track = 0; track < tracksInPattern; ++track)
            if (const auto* note = noteAt(track, step))
                velocities[static_cast<std::size_t>(track)] = note->velocity.value();
        return velocities;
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
constexpr int dSharp = 51;
constexpr int e = 52;
constexpr int fSharp = 54;
constexpr int g = 55;
constexpr int a = 57;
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
    {"a notch, and the turn has ended by itself",
     [](KeysRig& rig) {
         rig.wheel("width", 1);
         test::letTimeGoBy(untilTurnEnds);
     }},
    {"the same tempo again", [](KeysRig& rig) { rig.change(setTempo(rig.song().tempo)); }},
    {"the same shuffle again", [](KeysRig& rig) { rig.change(setShuffle(rig.song().shuffle)); }},
    {"a fader where it is", [](KeysRig& rig) { rig.change(setTrackVolume(1, rig.track().volume)); }},
    {"the same master volume again", [](KeysRig& rig) { rig.change(setMasterVolume(rig.song().masterVolume)); }},
    {"MUTE as it is", [](KeysRig& rig) { rig.change(setMuted(1, rig.track().mute)); }},
    {"SOLO as it is", [](KeysRig& rig) { rig.change(setSolo(1, rig.track().solo)); }},
    {"the same title again", [](KeysRig& rig) { rig.change(renameSong(rig.song().name)); }},
    {"the same velocity again", [](KeysRig& rig) { rig.setVelocity(rig.velocity()); }}};

/// Width stands at 30 before, so each of these changes the song once.
const std::vector<Movement> withChange{
    {"a notch of the wheel", [](KeysRig& rig) { rig.wheel("width", -1); }},
    {"a notch of the wheel on a control without steps", [](KeysRig& rig) { rig.wheel("cutoff", -1); }},
    {"an arrow key",
     [](KeysRig& rig) { CHECK(rig.tile("width")->keyPressed(juce::KeyPress{juce::KeyPress::downKey})); }},
    {"a drag", [](KeysRig& rig) { rig.drag("width", -10); }},
    {"a drag of Tune", [](KeysRig& rig) { rig.drag("tune", 40); }},
    {"a number that somebody types", [](KeysRig& rig) { rig.type("width", "12.5"); }},
    {"a double tap", [](KeysRig& rig) { Pointer{*rig.tile("width")}.doubleTap(); }},
    {"a tap on a control with two choices", [](KeysRig& rig) { Pointer{*rig.tile("lfo_sync")}.tap(); }},
    {"another wave", [](KeysRig& rig) { test::press(*rig.page, "Wave Saw"); }},
    {"Drum", [](KeysRig& rig) { rig.instrument.setDrum(!rig.instrument.isDrum()); }},
    {"another colour",
     [](KeysRig& rig) {
         const auto isGreen = rig.instrument.chosenColour() == juce::Colours::green;
         rig.instrument.setColour(isGreen ? juce::Colours::red : juce::Colours::green);
     }},
    {"another tempo", [](KeysRig& rig) { rig.change(setTempo(Tempo{rig.song().tempo.value() == 90 ? 91 : 90})); }},
    {"another shuffle",
     [](KeysRig& rig) { rig.change(setShuffle(Shuffle{rig.song().shuffle.value() == 60 ? 61 : 60})); }},
    {"a fader",
     [](KeysRig& rig) { rig.change(setTrackVolume(1, Volume{rig.track().volume.value() == 50 ? 51 : 50})); }},
    {"the master volume",
     [](KeysRig& rig) { rig.change(setMasterVolume(Volume{rig.song().masterVolume.value() == 50 ? 51 : 50})); }},
    {"MUTE", [](KeysRig& rig) { rig.change(setMuted(1, !rig.track().mute)); }},
    {"SOLO", [](KeysRig& rig) { rig.change(setSolo(1, !rig.track().solo)); }},
    {"another velocity", [](KeysRig& rig) { rig.setVelocity(rig.velocity() == 30 ? 31 : 30); }}};

/// Pastes C on the first step of the first track, from a later step of the same column.
void pasteC(KeysRig& rig, int velocity)
{
    rig.put(0, 9, test::noteWith(c, velocity));
    rig.app.workspace.select(SlotRect::single({0, 9}));
    rig.app.workspace.copy();
    rig.app.workspace.select(SlotRect::single({0, 0}));
    rig.app.workspace.paste();
}

const Movement& changeCalled(std::string_view name)
{
    return *std::ranges::find(withChange, name, &Movement::name);
}

} // namespace

TEST_CASE("a turn or another change that changes nothing lets a chord go on, and leaves it one step to undo")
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
        test::letTimeGoBy(untilTurnEnds);
        CHECK_FALSE(rig.app.workspace.hasOpenUndoGroup());
        rig.app.workspace.undo();
        CHECK(*rig.app.editor.snapshot() == *song);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("Velocity at the number of the note that is held changes nothing, so the chord stays one step to undo")
{
    KeysRig rig;
    rig.setVelocity(96);
    const auto hit = rig.app.workspace.pressKey(Pitch{c}, Press::none, KeyTouch{.velocity = Velocity{40}});
    REQUIRE(rig.velocity() == 96);
    rig.setVelocity(40);
    const auto second = rig.down(e);
    rig.up(hit);
    rig.up(second);
    CHECK(rig.notesOn(0) == Notes{c, e});
    CHECK(rig.velocitiesOn(0) == Notes{40, 40});
    CHECK(rig.cursorStep() == 1);
    CHECK(test::undoStepsIn(rig.app.editor) == 1);
}

TEST_CASE("Undo of a second hit on the held note, which still waited, shows the velocity of the first")
{
    KeysRig rig;
    auto& workspace = rig.app.workspace;
    rig.setVelocity(96);
    const auto first = workspace.pressKey(Pitch{c}, Press::none, KeyTouch{.velocity = Velocity{40}});
    rig.wheel("width", -1);
    rig.after(400);
    const auto second = workspace.pressKey(Pitch{c}, Press::none, KeyTouch{.velocity = Velocity{70}});
    REQUIRE(workspace.hasWaitingKeys());
    workspace.undo(); // It is written first, because it came last. Then Undo takes it back.
    CHECK(rig.velocitiesOn(0) == Notes{40});
    CHECK_FALSE(workspace.hasOpenChord()); // As after Undo of any note that a key has written.
    CHECK(rig.velocity() == 40);
    rig.up(first);
    rig.up(second);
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

TEST_CASE("a chord goes on over such a change: the next key joins it, and the cursor moves on once, at the end")
{
    for (const auto isPlaying : {false, true})
        for (const auto& [name, happens] : withChange) {
            CAPTURE(isPlaying);
            CAPTURE(name);
            KeysRig rig;
            rig.setWave(isPlaying ? Waveform::organ : Waveform::pulse);
            rig.instrument.set(controlInfo(Control::width), 30);
            rig.settle();
            const auto before = rig.file();
            const auto stepsBefore = test::undoStepsIn(rig.app.editor);
            if (isPlaying)
                rig.play();
            const auto first = rig.down(c);
            const auto second = rig.down(e);
            const auto withoutTurn = rig.file();
            rig.after(400);
            happens(rig);
            REQUIRE(rig.file() != withoutTurn);
            CHECK(rig.notesOn(0) == Notes{c, e});
            rig.after(400);
            const auto third = rig.down(g);
            rig.after(200);
            for (const auto key : {second, third}) {
                rig.up(key);
                CHECK(rig.notesOn(0) == Notes{c, e, g});
                CHECK(rig.cursorStep() == 0);
            }
            rig.up(first);
            CHECK(rig.notesOn(0) == Notes{c, e, g});
            CHECK(rig.cursorStep() == 1);
            CHECK(test::undoStepsIn(rig.app.editor) == stepsBefore + 3);
            for (int step = 0; step < 3; ++step)
                rig.app.workspace.undo();
            CHECK(rig.file() == before);
        }
}

TEST_CASE("every control of the synth panel lets a chord go on")
{
    for (const auto& info : controlTable()) {
        CAPTURE(info.id);
        KeysRig rig;
        const auto first = rig.down(c);
        const auto song = rig.app.editor.snapshot();
        rig.instrument.set(info, rig.instrument.value(info) == info.lowest ? info.highest : info.lowest);
        REQUIRE(rig.app.editor.snapshot() != song);
        const auto second = rig.down(e);
        CHECK(rig.notesOn(0) == Notes{c, e});
        rig.up(first);
        rig.up(second);
        CHECK(rig.cursorStep() == 1);
        CHECK(test::undoStepsIn(rig.app.editor) == 3);
    }
}

TEST_CASE("another sound from the list and a copy of the instrument still end the chord")
{
    const std::vector<Movement> others{
        {"another sound", [](KeysRig& rig) { rig.instrument.load(builtInPresets().back().sound); }},
        {"the arrow for the next sound", [](KeysRig& rig) { test::press(rig.page->titleRow(), "Next sound"); }},
        {"a copy", [](KeysRig& rig) { rig.instrument.addCopy(); }}};
    for (const auto& [name, happens] : others) {
        CAPTURE(name);
        KeysRig rig;
        const auto first = rig.down(c);
        const auto second = rig.down(e);
        happens(rig);
        CHECK_FALSE(rig.app.workspace.hasOpenChord());
        const auto third = rig.down(g);
        CHECK(rig.notesOn(0) == Notes{g, e});
        for (const auto key : {first, second, third})
            rig.up(key);
        CHECK(test::undoStepsIn(rig.app.editor) == 3);
    }
}

TEST_CASE("a melody without gaps keeps every note when a control turns during each of them")
{
    for (const auto isPlaying : {false, true}) {
        CAPTURE(isPlaying);
        KeysRig rig;
        const auto before = rig.file();
        if (isPlaying)
            rig.play();
        constexpr std::array melody{c, d, e, g, b};
        auto last = Press::none;
        for (const auto pitch : melody) {
            const auto key = rig.down(pitch);
            rig.wheel("width", -1); // While the key before is still down.
            rig.after(50);
            if (last != Press::none)
                rig.up(last);
            rig.after(200);
            rig.wheel("width", -1);
            rig.after(200);
            last = key;
        }
        rig.up(last);
        for (std::size_t step = 0; step < melody.size(); ++step)
            CHECK(rig.notesOn(static_cast<int>(step)) == Notes{melody[step]});
        CHECK(rig.cursorStep() == 5);
        CHECK(rig.width() == 40);
        const auto steps = test::undoStepsIn(rig.app.editor);
        CHECK(steps == 10); // A note and a turn, five times.
        for (int step = 0; step < steps; ++step)
            rig.app.workspace.undo();
        CHECK(rig.file() == before);
    }
}

TEST_CASE("a turn decides nothing about a key that still waits")
{
    for (const auto isMelody : {false, true}) {
        CAPTURE(isMelody);
        KeysRig rig;
        const auto first = rig.down(c);
        rig.after(300);
        const auto second = rig.down(e);
        REQUIRE(rig.app.workspace.hasWaitingKeys());
        rig.wheel("width", -1);
        CHECK(rig.width() == 49);
        CHECK(rig.app.workspace.hasWaitingKeys());
        CHECK(rig.notesOn(0) == Notes{c});
        rig.after(isMelody ? 60 : 160);
        rig.up(first);
        CHECK(rig.notesOn(0) == (isMelody ? Notes{c} : Notes{c, e}));
        CHECK(rig.notesOn(1) == (isMelody ? Notes{e} : Notes{}));
        rig.up(second);
        CHECK(rig.cursorStep() == (isMelody ? 2 : 1));
        CHECK(test::undoStepsIn(rig.app.editor) == 3);
    }
}

TEST_CASE("a turn goes on over the notes of a melody and of a chord as if there were no keys")
{
    KeysRig rig;
    Pointer wheel{*rig.tile("width")};
    const auto first = rig.down(c);
    wheel.turnWheelBy(-0.1f); // Less than half of a step.
    CHECK(rig.width() == 50);
    rig.up(first);
    const auto second = rig.down(d);
    wheel.turnWheelBy(-0.1f);
    CHECK(rig.width() == 49);
    const auto third = rig.down(g);
    wheel.turnWheelBy(-0.1f);
    CHECK(rig.width() == 49);
    rig.up(second);
    rig.up(third);
    wheel.turnWheelBy(-0.1f);
    CHECK(rig.width() == 48);
    CHECK(rig.notesOn(0) == Notes{c});
    CHECK(rig.notesOn(1) == Notes{d, g});
}

TEST_CASE("a note that is there already does not divide a turn")
{
    for (const auto isHeld : {true, false}) {
        CAPTURE(isHeld);
        KeysRig rig;
        const auto first = rig.down(c);
        if (!isHeld) {
            rig.up(first);
            rig.app.workspace.tapSlot({0, 0});
        }
        Pointer finger{*rig.tile("width")};
        finger.press();
        finger.moveBy(-10, 0);
        const auto between = rig.width();
        rig.down(c);
        finger.moveBy(-10, 0);
        finger.release();
        REQUIRE(between < 50);
        REQUIRE(rig.width() < between);
        rig.app.workspace.undo();
        CHECK(rig.width() == 50);
        CHECK(rig.notesOn(0) == Notes{c});
        CHECK(test::undoStepsIn(rig.app.editor) == 1);
    }
}

TEST_CASE("Undo goes back over notes and turns in the order in which they came, with the keys down and up")
{
    for (const auto areHeld : {true, false}) {
        CAPTURE(areHeld);
        KeysRig rig;
        rig.put(1, 0, Note{.pitch = Pitch{a}}); // The chord takes its slot, and Undo gives it back.
        std::vector<Press> keys;
        std::vector<std::string> files{rig.file()};
        const auto remember = [&] { files.push_back(rig.file()); };
        keys.push_back(rig.down(e));
        keys.push_back(rig.down(g));
        remember();
        rig.wheel("width", -1);
        rig.wheel("width", -1);
        remember();
        keys.push_back(rig.down(c)); // The lowest, so the others make room.
        CHECK(rig.notesOn(0) == Notes{c, e, g});
        remember();
        rig.wheel("cutoff", -1);
        remember();
        rig.wheel("width", -1);
        remember();
        if (!areHeld)
            for (const auto key : keys)
                rig.up(key);
        const auto last = files.size() - 1;
        for (auto step = last; step > 0; --step) {
            CAPTURE(step);
            CHECK(rig.file() == files[step]);
            rig.app.workspace.undo();
        }
        CHECK(rig.file() == files.front());
        CHECK(test::undoStepsIn(rig.app.editor) == 1); // The note that stood there before.
        for (std::size_t step = 1; step <= last; ++step) {
            CAPTURE(step);
            rig.app.workspace.redo();
            CHECK(rig.file() == files[step]);
        }
        CHECK_FALSE(rig.app.editor.canRedo());
        if (areHeld)
            for (const auto key : keys)
                rig.up(key);
        CHECK(rig.file() == files.back());
        CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());
    }
}

TEST_CASE("Undo and Redo of such a change let a held chord go on: the next key joins it, and Auto step comes once")
{
    for (const auto isPlaying : {false, true})
        for (const auto& [name, happens] : withChange) {
            CAPTURE(isPlaying);
            CAPTURE(name);
            KeysRig rig;
            rig.instrument.set(controlInfo(Control::width), 30);
            rig.settle();
            const auto before = rig.file();
            const auto stepsBefore = test::undoStepsIn(rig.app.editor);
            if (isPlaying)
                rig.play();
            std::vector<Press> keys{rig.down(c), rig.down(e)};
            rig.after(400);
            const auto withoutTurn = rig.file();
            happens(rig);
            const auto withTurn = rig.file();
            REQUIRE(withTurn != withoutTurn);
            rig.app.workspace.undo();
            CHECK(rig.file() == withoutTurn);
            rig.app.workspace.redo();
            CHECK(rig.file() == withTurn);
            rig.app.workspace.undo();
            CHECK(rig.file() == withoutTurn);
            rig.after(400);
            keys.push_back(rig.down(g));
            rig.after(200);
            for (const auto key : keys) {
                CHECK(rig.cursorStep() == 0);
                rig.up(key);
                CHECK(rig.notesOn(0) == Notes{c, e, g});
            }
            CHECK(rig.cursorStep() == 1);
            CHECK(test::undoStepsIn(rig.app.editor) == stepsBefore + 2);
            rig.app.workspace.undo();
            CHECK(rig.file() == withoutTurn);
            rig.app.workspace.undo();
            CHECK(rig.file() == before);
        }
}

TEST_CASE("with C and E held, Undo and Redo of such a change let A join, and of a note they end the chord")
{
    struct Case {
        // t is the change, w a turn of Width, p another tempo, v another velocity, g the key G, u Undo and r Redo.
        std::string_view actions;
        Notes withA;
    };
    constexpr std::array cases{
        Case{"tu", {c, e, a}},
        Case{"tur", {c, e, a}},
        Case{"tururu", {c, e, a}},
        Case{"tttuuu", {c, e, a}},
        Case{"tttuuurr", {c, e, a}},
        Case{"tgtu", {c, e, g, a}},
        Case{"tugturu", {c, e, g, a}},
        Case{"twuu", {c, e, a}},
        Case{"wtuurr", {c, e, a}},
        Case{"wtgwtuu", {c, e, g, a}},
        Case{"vpwuuu", {c, e, a}},
        Case{"wvpuuurrr", {c, e, a}},
        Case{"pvgwvpuuu", {c, e, g, a}},
        Case{"tvgvtuurur", {c, e, g, a}},
        // The Undo of a note ends the chord. A begins the next one at the cursor, in the place of C.
        Case{"tgu", {a, e}},
        Case{"wtguw", {a, e}},
        Case{"vpgvuuv", {a, e}},
        Case{"vgwuuuur", {a, e}},
        Case{"tguu", {a, e}},
        Case{"tguur", {a, e}},
        Case{"tugu", {a, e}},
        Case{"tuu", {a}},
        Case{"tuur", {a, e}},
        Case{"tuurr", {a, e}},
        Case{"tuurru", {a, e}},
        Case{"u", {a}},
        Case{"ur", {a, e}},
    };
    const auto check = [](const Movement& change, const Case& mixed, bool isPlaying) {
        CAPTURE(change.name);
        CAPTURE(mixed.actions);
        CAPTURE(isPlaying);
        KeysRig rig;
        if (isPlaying)
            rig.play();
        std::vector<Press> keys{rig.down(c), rig.down(e)};
        for (const auto action : mixed.actions) {
            rig.run(1000);
            if (action == 't')
                change.happens(rig);
            else if (action == 'w')
                rig.drag("width", -10);
            else if (action == 'p')
                changeCalled("another tempo").happens(rig);
            else if (action == 'v')
                changeCalled("another velocity").happens(rig);
            else if (action == 'g')
                keys.push_back(rig.down(g));
            else
                action == 'u' ? rig.app.workspace.undo() : rig.app.workspace.redo();
        }
        const auto withoutA = rig.file();
        keys.push_back(rig.down(a));
        CHECK(rig.notesOn(0) == mixed.withA);
        rig.app.workspace.undo();
        CHECK(rig.file() == withoutA);
        for (const auto key : keys)
            rig.up(key);
        CHECK(rig.cursorStep() == 0); // That Undo took back a note.
        CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());
    };
    constexpr std::array names{"a drag", "another tempo", "another shuffle", "a fader",
                               "the master volume", "MUTE", "SOLO", "another velocity"};
    for (const auto name : names)
        for (const auto& mixed : cases)
            for (const auto isPlaying : {false, true})
                check(changeCalled(name), mixed, isPlaying);
}

TEST_CASE("Undo right after a key takes back that key and not the turn before it, unless the key has written nothing")
{
    for (const auto isInChord : {false, true}) {
        CAPTURE(isInChord);
        KeysRig rig;
        rig.down(c);
        rig.down(e);
        rig.drag("width", -10);
        rig.after(300);
        const auto newest = rig.down(isInChord ? c : g);
        REQUIRE(rig.app.workspace.hasWaitingKeys());
        rig.app.workspace.undo();
        CHECK(rig.width() == (isInChord ? 50 : 48));
        CHECK(rig.notesOn(0) == Notes{c, e});
        rig.after(300);
        rig.down(a);
        rig.after(200);
        rig.up(newest);
        CHECK(rig.notesOn(0) == (isInChord ? Notes{c, e, a} : Notes{a, e}));
    }
}

TEST_CASE("Undo of any other change ends a held chord, also when the chord has written nothing yet")
{
    const std::vector<Movement> before{
        {"another sound", [](KeysRig& rig) { rig.instrument.load(builtInPresets().back().sound); }},
        {"another sound with the same name",
         [](KeysRig& rig) {
             auto other = rig.sound();
             other.isDrum = !other.isDrum;
             rig.instrument.load(other);
         }},
        {"a new column", [](KeysRig& rig) { rig.change(addColumn(1)); }},
        {"the same key, hit softer", [](KeysRig& rig) { rig.up(rig.hit(c, 40)); }},
        {"the same note pasted, but softer", [](KeysRig& rig) { pasteC(rig, 40); }},
        {"a kind of change that no part of the app makes yet", [](KeysRig& rig) {
             rig.change({"Keep sound", std::nullopt, [](Song& song) -> Status {
                             song.savedSounds.push_back(song.instruments.front());
                             return Done{};
                         }});
         }}};
    const auto check = [](const Movement& change, bool goesOn) {
        CAPTURE(change.name);
        KeysRig rig;
        rig.instrument.set(controlInfo(Control::width), 30);
        rig.settle();
        rig.up(rig.down(c));
        rig.app.workspace.tapSlot({0, 0});
        change.happens(rig);
        rig.app.workspace.tapSlot({0, 0});
        const auto song = rig.app.editor.snapshot();
        rig.down(c);
        REQUIRE(rig.app.editor.snapshot() == song);
        rig.app.workspace.undo();
        REQUIRE(*rig.app.editor.snapshot() != *song);
        rig.down(e);
        CHECK(rig.notesOn(0) == (goesOn ? Notes{c, e} : Notes{e}));
    };
    for (const auto& change : before)
        check(change, false);
    for (const auto& change : withChange)
        check(change, true);
}

TEST_CASE("Undo of what held keys have written ends the chord, also when only a velocity was new, and so does Redo")
{
    struct Situation {
        std::string_view name;
        std::function<void(KeysRig&)> prepare; ///< What stands on the step before.
        std::vector<int> held;                 ///< All of them at 80.
        Notes afterG;                          ///< G begins a new chord, so it takes the place of C.
    };
    const auto cAt40 = [](KeysRig& rig) { rig.put(0, 0, test::noteWith(c, 40)); };
    const std::vector<Situation> situations{
        {"the same note", cAt40, {c}, {g}},
        {"the same note of another instrument",
         [](KeysRig& rig) {
             rig.change(addInstrument({.name = "Second"}));
             rig.put(0, 0, Note{.pitch = Pitch{c}, .instrument = InstrumentNumber{2}, .velocity = Velocity{40}});
         },
         {c},
         {g}},
        {"the same chord",
         [=](KeysRig& rig) {
             cAt40(rig);
             rig.put(1, 0, test::noteWith(e, 40));
         },
         {c, e},
         {g, e}},
        {"the same note between others",
         [=](KeysRig& rig) {
             cAt40(rig);
             rig.put(1, 0, test::noteWith(a, 50));
             rig.put(2, 0, Stop{});
         },
         {c},
         {g, a}}};
    for (const auto& [name, prepare, held, afterG] : situations)
        for (const auto isPlaying : {false, true})
            for (const std::string_view actions : {"u", "ur", "uru"}) { // u is Undo, r is Redo.
                CAPTURE(name);
                CAPTURE(isPlaying);
                CAPTURE(actions);
                KeysRig rig;
                rig.app.toggles.set(Toggle::tapSwitchesInstrument, false);
                prepare(rig);
                rig.app.workspace.tapSlot({0, 0});
                REQUIRE(rig.velocity() == 40);
                if (isPlaying)
                    rig.play();
                const Song before = rig.song();
                std::vector<Press> keys;
                for (const int pitch : held)
                    keys.push_back(rig.hit(pitch, 80));
                rig.after(300);
                const Song written = rig.song();
                REQUIRE(written != before);
                for (const char action : actions)
                    action == 'u' ? rig.app.workspace.undo() : rig.app.workspace.redo();
                const bool isTakenBack = actions.ends_with('u');
                CHECK(rig.song() == (isTakenBack ? before : written));
                CHECK_FALSE(rig.app.workspace.hasOpenChord());
                CHECK(rig.velocity() == (isTakenBack ? 40 : 80));
                const auto newest = rig.down(g);
                rig.after(300);
                CHECK(rig.notesOn(0) == afterG);
                CHECK(rig.velocitiesOn(0)[0] == (isTakenBack ? 40 : 80));
                rig.up(newest);
                for (const auto key : keys)
                    rig.up(key);
                CHECK(rig.cursorStep() == 1);
            }
}

TEST_CASE("Redo of a note that was only hit or pasted harder ends a chord that has written nothing")
{
    const std::vector<Movement> changes{{"a key", [](KeysRig& rig) { rig.up(rig.hit(c, 80)); }},
                                        {"Paste", [](KeysRig& rig) { pasteC(rig, 80); }}};
    for (const auto& change : changes) {
        CAPTURE(change.name);
        KeysRig rig;
        auto& workspace = rig.app.workspace;
        rig.put(0, 0, test::noteWith(c, 40));
        workspace.tapSlot({0, 0});
        change.happens(rig);
        workspace.undo();
        workspace.tapSlot({0, 0});
        const auto held = rig.hit(c, 40); // The same as the note that is there, so Redo is still possible.
        REQUIRE(workspace.hasOpenChord());
        workspace.redo();
        CHECK(rig.velocitiesOn(0) == Notes{80});
        CHECK_FALSE(workspace.hasOpenChord());
        rig.down(g);
        rig.after(300);
        CHECK(rig.notesOn(0) == Notes{g});
        rig.up(held);
    }
}

TEST_CASE("Undo or Redo that brings another column on the screen ends a held chord, whatever the step was")
{
    const std::vector<Movement> steps{
        {"Velocity", [](KeysRig& rig) { rig.setVelocity(60); }},
        {"the same note pasted, but softer", [](KeysRig& rig) { pasteC(rig, 60); }},
        // No part of the app makes such a change yet.
        {"a tempo that belongs to a column",
         [](KeysRig& rig) { rig.change({"Tempo", 1, setTempo(Tempo{90}).change}); }}};
    for (const auto& step : steps)
        for (const auto isRedo : {false, true})
            for (const auto isPlaying : {false, true}) {
                CAPTURE(step.name);
                CAPTURE(isRedo);
                CAPTURE(isPlaying);
                KeysRig rig;
                auto& workspace = rig.app.workspace;
                rig.change(addColumn(1));
                for (const int place : {0, 1})
                    rig.change(setSlot(place, {0, 0}, test::noteWith(c, 100)));
                workspace.showPlace(1);
                workspace.tapSlot({0, 0});
                step.happens(rig);
                if (isRedo)
                    workspace.undo();
                workspace.showPlace(0);
                if (isPlaying)
                    rig.play();
                workspace.tapSlot({0, 0});
                const auto song = rig.app.editor.snapshot();
                const auto held = rig.hit(c, 100); // The same as the note that is there, so it writes nothing.
                rig.after(300);
                REQUIRE(workspace.hasOpenChord());
                REQUIRE(rig.app.editor.snapshot() == song);

                isRedo ? workspace.redo() : workspace.undo();
                CHECK(workspace.shownPlace() == 1);
                CHECK_FALSE(workspace.hasOpenChord());
                CHECK(rig.velocity() == rig.velocitiesOn(0)[0]); // The slider shows the note there.
                const auto newest = rig.down(g);
                rig.after(300);
                CHECK(rig.notesOn(0) == Notes{g}); // Where the person sees it.
                CHECK(workspace.shownPlace() == 1);
                workspace.showPlace(0);
                CHECK(rig.notesOn(0) == Notes{c});
                rig.up(newest);
                rig.up(held);
                CHECK(rig.cursorStep() == 1);
            }
}

TEST_CASE("a column that the music reaches lets a held chord go on, and so does Undo of Velocity while it is shown")
{
    for (const auto isShownStill : {true, false}) {
        CAPTURE(isShownStill);
        KeysRig rig;
        auto& workspace = rig.app.workspace;
        rig.change(addColumn(1));
        rig.change(setSlot(1, {0, 0}, test::noteWith(c, 40)));
        workspace.showPlace(0);
        workspace.tapSlot({0, 0});
        const std::vector<Press> keys{rig.down(c), rig.down(e)};
        workspace.showPlace(1); // As the song does when it goes on.
        rig.setVelocity(60);
        if (!isShownStill)
            workspace.showPlace(0);
        CHECK(workspace.hasOpenChord());
        workspace.undo();
        CHECK(workspace.shownPlace() == 1);
        CHECK(workspace.hasOpenChord() == isShownStill);
        const auto newest = rig.down(g);
        rig.after(300);
        CHECK(rig.notesOn(0) == (isShownStill ? Notes{c} : Notes{g}));
        workspace.showPlace(0);
        CHECK(rig.notesOn(0) == (isShownStill ? Notes{c, e, g} : Notes{c, e}));
        rig.up(newest);
        for (const auto key : keys)
            rig.up(key);
    }
}

TEST_CASE("Undo and Redo of Velocity in another column take the slider along with the note there, with a key held")
{
    KeysRig rig;
    auto& workspace = rig.app.workspace;
    for (const int place : {1, 2}) {
        rig.change(addColumn(place));
        rig.change(setSlot(place, {0, 0}, test::noteWith(c, 40)));
    }
    workspace.showPlace(0);
    workspace.tapSlot({0, 0});
    const auto held = rig.hit(c, 40);
    workspace.showPlace(1); // As the song does when it goes on.
    rig.setVelocity(60);
    workspace.showPlace(2);
    workspace.undo();
    CHECK(workspace.shownPlace() == 1);
    CHECK(rig.velocitiesOn(0) == Notes{40});
    CHECK(rig.velocity() == 40);
    workspace.showPlace(2);
    workspace.redo();
    CHECK(workspace.shownPlace() == 1);
    CHECK(rig.velocitiesOn(0) == Notes{60});
    CHECK(rig.velocity() == 60);
    CHECK_FALSE(workspace.hasOpenChord()); // The first of the two has ended it.
    const auto newest = rig.down(g);
    rig.after(300);
    CHECK(rig.notesOn(0) == Notes{g});
    CHECK(rig.velocitiesOn(0) == Notes{60});
    workspace.showPlace(0);
    CHECK(rig.notesOn(0) == Notes{c});
    rig.up(newest);
    rig.up(held);
}

TEST_CASE("a fifth key after turns begins the next chord when one of the four is up already")
{
    for (const auto apart : {0, 200}) { // In milliseconds.
        CAPTURE(apart);
        KeysRig rig;
        std::vector<Press> keys{rig.down(a)};
        rig.wheel("width", -1);
        rig.after(apart);
        keys.push_back(rig.down(dSharp));
        rig.wheel("width", -1);
        rig.after(apart);
        keys.push_back(rig.down(fSharp));
        const auto tapped = rig.down(e);
        rig.after(apart);
        rig.up(tapped);
        CHECK(rig.notesOn(0) == Notes{dSharp, e, fSharp, a});
        keys.push_back(rig.down(g));
        CHECK(rig.notesOn(0) == Notes{dSharp, e, fSharp, a});
        CHECK(rig.notesOn(1) == Notes{g});
        for (const auto key : keys)
            rig.up(key);
        CHECK(rig.cursorStep() == 2);
        CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());
    }
}

TEST_CASE("Undo while keys are held and a finger still turns takes back the turn, and both go on")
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
    rig.down(g);
    CHECK(rig.notesOn(0) == Notes{c, e, g});
    rig.app.workspace.undo();
    CHECK(rig.notesOn(0) == Notes{c, e});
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

TEST_CASE("a held chord that Width turns sounds as if it had begun at that Width, on every other wave too, and Undo turns it back")
{
    struct Heard {
        std::vector<float> narrow;
        std::vector<float> again;
    };
    enum class Width { alwaysPlain, alwaysNarrow, turned };
    constexpr double narrow = 11;
    const auto heard = [](Waveform wave, Width kind) {
        KeysRig rig(false);
        rig.setWave(wave);
        if (kind == Width::alwaysNarrow)
            rig.instrument.set(controlInfo(Control::width), narrow);
        for (const auto pitch : {c, e, g, b})
            rig.down(pitch);
        rig.record(4800);
        for (int notch = 0; notch < 40; ++notch) {
            if (kind == Width::turned)
                rig.wheel("width", -1);
            const auto now = rig.record(441);
            CHECK(*std::ranges::max_element(now) > 0.01f);
        }
        CHECK(rig.width() == (kind == Width::alwaysPlain ? 50 : narrow));
        rig.record(4800); // Until the last change has come in.
        Heard result{rig.record(4800), {}};
        if (kind == Width::turned)
            rig.app.workspace.undo();
        rig.record(4800);
        result.again = rig.record(4800);
        return result;
    };
    const auto farthest = [](const std::vector<float>& one, const std::vector<float>& other) {
        float most = 0;
        for (std::size_t frame = 0; frame < one.size(); ++frame)
            most = std::max(most, std::abs(one[frame] - other[frame]));
        return most;
    };
    for (int wave = 0; wave < static_cast<int>(Waveform::hiss); ++wave) {
        CAPTURE(wave);
        const auto plainAlways = heard(static_cast<Waveform>(wave), Width::alwaysPlain);
        const auto narrowAlways = heard(static_cast<Waveform>(wave), Width::alwaysNarrow);
        const auto turned = heard(static_cast<Waveform>(wave), Width::turned);
        CHECK(farthest(plainAlways.narrow, narrowAlways.narrow) > 0.05f);
        CHECK(farthest(turned.narrow, narrowAlways.narrow) < 0.001f);
        CHECK(farthest(turned.again, plainAlways.again) < 0.001f);
    }
}

TEST_CASE("a chord on keys sounds the same as in the song, at a Width of its own")
{
    struct Sound {
        Waveform wave;
        double width;
    };
    for (const auto sound : {Sound{Waveform::pulse, 50}, Sound{Waveform::pulse, 30}, Sound{Waveform::pulse, 7.25},
             Sound{Waveform::organ, 7.25}, Sound{Waveform::saw, 30}}) {
        CAPTURE(static_cast<int>(sound.wave));
        CAPTURE(sound.width);
        const auto played = [sound](bool byKeys) {
            KeysRig rig;
            rig.setWave(sound.wave);
            rig.instrument.set(*std::ranges::find(controlTable(), "width", &ControlInfo::id), sound.width);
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

namespace {

struct KeyAction {
    enum class Kind { down, up, slide } kind;
    int pause; // Before it, in milliseconds.
    std::size_t key;
    int pitch;
};

/// Up to six fingers at random times. A finger that is down goes up or slides, and one that is up goes down.
std::vector<KeyAction> randomKeys(std::mt19937& dice, int count)
{
    const auto pick = [&dice](int among) { return static_cast<int>(dice() % static_cast<unsigned>(among)); };
    constexpr std::array pauses{0, 10, 40, 60, 90, 110, 200, 400};
    std::array<bool, 6> isDown{};
    std::vector<KeyAction> actions;
    for (int action = 0; action < count; ++action) {
        const auto key = static_cast<std::size_t>(pick(static_cast<int>(isDown.size())));
        const auto kind = !isDown[key]        ? KeyAction::Kind::down
                          : pick(6) == 0 ? KeyAction::Kind::slide
                                         : KeyAction::Kind::up;
        isDown[key] = kind != KeyAction::Kind::up;
        actions.push_back({kind, pauses[static_cast<std::size_t>(pick(static_cast<int>(pauses.size())))], key,
                           c + pick(12)});
    }
    return actions;
}

} // namespace

TEST_CASE("random keys write the same notes with such changes, their Undo and their Redo in between as without them")
{
    struct Outcome {
        std::vector<Pattern> patterns; // All with the same velocity, because that is what one of the changes is about.
        SlotPosition cursor;
        std::vector<bool> isSilent; // Of each key that went down.

        bool operator==(const Outcome&) const = default;
    };
    const auto withoutVelocities = [](std::vector<Pattern> patterns) {
        for (auto& pattern : patterns)
            for (auto& slots : pattern.slots)
                for (auto& slot : slots)
                    if (auto* note = std::get_if<Note>(&slot))
                        note->velocity = Velocity{1};
        return patterns;
    };
    const auto play = [&](const std::vector<KeyAction>& actions, bool isPlaying, std::optional<unsigned> turnSeed) {
        KeysRig rig;
        rig.instrument.set(controlInfo(Control::width), 30);
        rig.settle();
        if (isPlaying)
            rig.play();
        std::mt19937 dice(turnSeed.value_or(0));
        std::array<Press, 6> held{};
        Outcome outcome;
        const auto turn = [&] {
            for (auto times = turnSeed ? dice() % 3 : 0; times > 0; --times) {
                const auto before = rig.app.editor.snapshot();
                const auto hadWaiting = rig.app.workspace.hasWaitingKeys();
                withChange[dice() % withChange.size()].happens(rig);
                rig.settle();
                // Undo would decide about a key that waits. One that has waited until now can come after the turn, and
                // change no more than a velocity. Then Undo would take back that key, and not the turn.
                const auto after = rig.app.editor.snapshot();
                const auto canUndoTurn = !hadWaiting && *after != *before
                    && withoutVelocities(after->patterns) == withoutVelocities(before->patterns);
                for (auto way = canUndoTurn ? dice() % 4 : 0; way > 0; --way) {
                    rig.app.editor.canRedo() ? rig.app.workspace.redo() : rig.app.workspace.undo();
                    rig.settle();
                }
                if (rig.tile("width") == nullptr) { // Only a pulse has a width.
                    test::press(*rig.page, "Wave Pulse");
                    rig.settle();
                }
            }
        };
        for (const auto& action : actions) {
            turn();
            rig.after(action.pause);
            turn();
            auto& press = held[action.key];
            const auto before = press;
            if (action.kind == KeyAction::Kind::up) {
                press = Press::none;
            } else {
                press = rig.app.workspace.pressKey(Pitch{action.pitch}, before);
                outcome.isSilent.push_back(press == Press::none);
            }
            if (before != Press::none && before != press)
                rig.up(before);
        }
        turn();
        for (const auto press : held)
            if (press != Press::none)
                rig.up(press);
        outcome.patterns = withoutVelocities(rig.app.editor.song().patterns);
        outcome.cursor = rig.app.workspace.cursor();
        return outcome;
    };
    for (unsigned seed = 0; seed < 24; ++seed) {
        CAPTURE(seed);
        std::mt19937 dice(seed);
        const auto actions = randomKeys(dice, 40);
        const auto isPlaying = seed % 8 == 0; // Those take the longest.
        CHECK((play(actions, isPlaying, seed) == play(actions, isPlaying, std::nullopt)));
    }
}

namespace {

/// What the spec says about keys that all come at one time, turns, the tempo, Velocity and Undo.
class Model {
public:
    struct State {
        std::array<Notes, stepCount> notes{};
        std::array<Notes, stepCount> velocities{}; // 0 where there is no note.
        double width = 50;
        bool isDrum = false;
        int tempo = 120;

        bool operator==(const State&) const = default;
    };

    const State& state() const { return now; }
    int velocity() const { return nextVelocity; }
    int cursor() const { return step; }
    SlotRect selection() const { return {.track = 0, .step = step, .tracks = tracksSelected, .steps = 1}; }
    bool canUndo() const { return at > 0 || now != history[at]; }
    bool canRedo() const { return at + 1 < history.size() && now == history[at]; }

    /// Whether four tracks are taken, so that a key can find none. Its pitch can be down already, on an older key that
    /// has lost its track to a newer one.
    bool isFull(const std::map<Press, int>& down) const
    {
        std::set<int> taken;
        for (const auto& [press, held] : down)
            taken.insert(held);
        if (chord)
            for (const auto& [pitch, velocity] : chord->notes)
                taken.insert(pitch);
        return taken.size() >= tracksInPattern;
    }

    void keyDown(Press key, int pitch, int velocity)
    {
        if (chord && chord->notes.size() == tracksInPattern && !chord->notes.contains(pitch))
            endChord(true);
        if (!chord)
            chord = Chord{now.notes[place()], now.velocities[place()], {}, {}};
        chord->notes[pitch] = velocity;
        chord->keys.insert(key);
        auto slots = chord->before;
        auto velocities = chord->velocitiesBefore;
        for (std::size_t track = 0; const auto& note : chord->notes) {
            slots[track] = note.first;
            velocities[track++] = note.second;
        }
        if (slots != now.notes[place()] || velocities != now.velocities[place()])
            write(Writer::keys);
        now.notes[place()] = slots;
        now.velocities[place()] = velocities;
    }

    void keyUp(Press key)
    {
        if (chord && chord->keys.erase(key) > 0 && chord->keys.empty())
            endChord(true);
    }

    void turnTo(double width)
    {
        if (width == now.width)
            return;
        write(Writer::finger);
        now.width = width;
    }
    void fingerUp()
    {
        if (writer == Writer::finger)
            write(Writer::nobody);
    }
    void switchDrum()
    {
        write(Writer::nobody);
        now.isDrum = !now.isDrum;
        finishStep();
    }
    /// What changes nothing leaves the step of the keys open. It only ends the turn of another finger.
    void setTempo(int tempo)
    {
        if (tempo == now.tempo)
            return fingerUp();
        write(Writer::nobody);
        now.tempo = tempo;
        finishStep();
    }

    /// By a slider that is let go of at once, or by a number.
    void setVelocity(int velocity)
    {
        nextVelocity = velocity;
        const auto ofNote = now.velocities[place()].front();
        if (ofNote == 0 || ofNote == velocity)
            return fingerUp();
        write(Writer::nobody);
        now.velocities[place()].front() = velocity;
        finishStep();
        takeOverVelocities();
    }

    void goThroughHistory(bool isBackwards)
    {
        write(Writer::nobody);
        const auto from = at;
        if (isBackwards && at > 0)
            --at;
        else if (!isBackwards && at + 1 < history.size())
            ++at;
        // What keys have written is notes, also when only a velocity was new in it.
        const auto hasSameNotes = at != from && !isOfKeys[std::max(from, at)] && history[at].notes == now.notes;
        if (!hasSameNotes)
            endChord(false);
        const auto velocityBefore = now.velocities[place()].front();
        now = history[at];
        takeOverVelocities();
        const auto ofNote = now.velocities[place()].front();
        if (at != from && ofNote != 0 && (!chord || ofNote != velocityBefore))
            nextVelocity = ofNote; // The slider shows the note under the cursor.
    }

private:
    enum class Writer { nobody, keys, finger };
    struct Chord {
        Notes before;
        Notes velocitiesBefore;
        std::map<int, int> notes; // Their velocities by their pitches.
        std::set<Press> keys;
    };

    std::size_t place() const { return static_cast<std::size_t>(step); }

    void takeOverVelocities()
    {
        if (!chord)
            return;
        std::size_t track = 0;
        for (auto& [pitch, velocity] : chord->notes)
            velocity = now.velocities[place()][track++];
        for (; track < tracksInPattern; ++track)
            chord->velocitiesBefore[track] = now.velocities[place()][track];
    }

    /// Notes and a turn that alternate are steps of their own.
    void write(Writer next)
    {
        if (writer != next)
            finishStep();
        writer = next;
    }
    void finishStep()
    {
        if (now == history[at])
            return;
        history.resize(at + 1);
        isOfKeys.resize(at + 1);
        history.push_back(now);
        isOfKeys.push_back(writer == Writer::keys);
        ++at;
    }
    void endChord(bool movesOn)
    {
        if (!chord)
            return;
        if (movesOn) {
            step = (step + 1) % stepCount;
            tracksSelected = static_cast<int>(chord->notes.size());
        }
        chord.reset();
        if (writer == Writer::keys)
            write(Writer::nobody);
    }

    State now;
    std::vector<State> history{State{}};
    std::vector<bool> isOfKeys{false}; // Whether keys have made the step that led to each of these.
    std::size_t at = 0;
    int step = 0;
    int tracksSelected = 1;
    int nextVelocity = 127;
    std::optional<Chord> chord;
    Writer writer = Writer::nobody;
};

} // namespace

TEST_CASE("random chords, turns, tempos, velocities, Undo and Redo do what a simple model does")
{
    for (unsigned seed = 0; seed < 60; ++seed) {
        CAPTURE(seed);
        std::mt19937 dice(seed);
        const auto pick = [&dice](int count) { return static_cast<int>(dice() % static_cast<unsigned>(count)); };
        KeysRig rig;
        if (seed % 4 == 0)
            rig.play();
        Model model;
        const auto start = rig.file();
        std::map<Press, int> held;
        Pointer finger{*rig.tile("width")};
        bool isFingerDown = false;
        std::string log;
        const auto check = [&] {
            CAPTURE(log);
            for (int step = 0; step < stepCount; ++step) {
                CAPTURE(step);
                REQUIRE(rig.notesOn(step) == model.state().notes[static_cast<std::size_t>(step)]);
                REQUIRE(rig.velocitiesOn(step) == model.state().velocities[static_cast<std::size_t>(step)]);
            }
            REQUIRE(rig.velocity() == model.velocity());
            REQUIRE(rig.width() == model.state().width);
            REQUIRE(rig.instrument.isDrum() == model.state().isDrum);
            REQUIRE(rig.song().tempo.value() == model.state().tempo);
            REQUIRE(rig.cursorStep() == model.cursor());
            REQUIRE(rig.app.workspace.selection() == model.selection());
            REQUIRE(rig.app.editor.canUndo() == model.canUndo());
            REQUIRE(rig.app.editor.canRedo() == model.canRedo());
        };
        const auto letGoOf = [&](std::map<Press, int>::iterator key) {
            rig.up(key->first);
            model.keyUp(key->first);
            held.erase(key);
        };
        for (int action = 0; action < 90; ++action) {
            if (rig.app.workspace.isPlaying())
                rig.run(1000);
            const auto what = pick(14);
            log += " " + std::to_string(what);
            if (what < 4) {
                const auto pitch = c + pick(12);
                const auto isHit = pick(3) == 0; // On a MIDI keyboard.
                const auto velocity = isHit ? 1 + pick(127) : rig.velocity();
                const auto key =
                    rig.app.workspace.pressKey(Pitch{pitch}, Press::none, {.velocity = Velocity{velocity}, .when = {}});
                CAPTURE(log);
                if (key == Press::none) {
                    REQUIRE(model.isFull(held));
                    continue;
                }
                model.keyDown(key, pitch, velocity);
                held.emplace(key, pitch);
            } else if (what < 6) {
                if (!held.empty())
                    letGoOf(std::next(held.begin(), pick(static_cast<int>(held.size()))));
            } else if (what < 9) {
                if (!std::exchange(isFingerDown, true))
                    finger.press();
                finger.moveBy(static_cast<float>(5 * (pick(9) - 5)), 0);
                model.turnTo(rig.width()); // How far a drag goes is for other tests.
                if (pick(3) == 0) {
                    finger.release();
                    isFingerDown = false;
                    model.fingerUp();
                }
            } else if (what == 9 && pick(2) == 0) {
                rig.instrument.setDrum(!rig.instrument.isDrum());
                model.switchDrum();
            } else if (what == 9) {
                const auto tempo = 100 + pick(40); // Sometimes the same again.
                rig.change(setTempo(Tempo{tempo}));
                model.setTempo(tempo);
            } else if (what < 12) {
                const auto velocity = pick(4) == 0 ? rig.velocity() : 1 + pick(127);
                const auto slider = pick(2) == 0 ? rig.page.get() : nullptr;
                rig.app.workspace.setVelocity(Velocity{velocity}, slider);
                rig.app.workspace.letGoOfSlider(slider);
                model.setVelocity(velocity);
            } else {
                const auto isBackwards = pick(3) > 0;
                isBackwards ? rig.app.workspace.undo() : rig.app.workspace.redo();
                model.goThroughHistory(isBackwards);
            }
            check();
        }
        while (!held.empty())
            letGoOf(held.begin());
        finger.release();
        model.fingerUp();
        check();
        CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());
        while (model.canRedo()) {
            rig.app.workspace.redo();
            model.goThroughHistory(false);
            check();
        }
        const auto end = rig.file();
        while (model.canUndo()) {
            rig.app.workspace.undo();
            model.goThroughHistory(true);
            check();
        }
        CHECK(rig.file() == start);
        while (rig.app.editor.canRedo())
            rig.app.workspace.redo();
        CHECK(rig.file() == end);
    }
}
