// Width turns with the mouse in the open synth panel while a hand plays with Write and Auto step on: on the keys of the
// screen, on the computer's keyboard and on a MIDI keyboard.

#include "PlayedPage.h"
#include "synth/ControlTile.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct TurningPage : PlayedPage {
    explicit TurningPage(Keys keysToPlay) : PlayedPage(keysToPlay) { open("Edit"); }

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
