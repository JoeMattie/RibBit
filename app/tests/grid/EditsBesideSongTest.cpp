// While the song plays, an edit in the grid is heard beside it. The song itself loses nothing.

#include "../TimeGoesBy.h"
#include "TestGrid.h"

#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using test::TestGrid;

namespace {
constexpr int track = 3;
constexpr SlotPosition edited{track, 14}, emptySlot{track, 20};
constexpr int oneStep = 5513; // At 120 beats per minute.
constexpr float silent = 0.001f;

// On one track a long note, a glide that starts from it, and the note to edit, which has an instrument of its own.
// A note on the track above makes a block with it.
Song songToEdit(double volumeOfEdited)
{
    auto song = songWithFourPatterns();
    song.instruments.resize(2);
    song.instruments.back().controls["volume"] = volumeOfEdited;
    auto& pattern = song.patterns.front();
    pattern.at({track, 0}) = Note{.pitch = Pitch{48}};
    pattern.at({track, 8}) = Note{.pitch = Pitch{55}, .glide = true};
    pattern.at(edited) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{2}};
    pattern.at({track - 1, 15}) = Note{.pitch = Pitch{67}, .instrument = InstrumentNumber{2}};
    pattern.at({track, 24}) = Stop{};
    return song;
}

// It plays, and keeps everything that was heard.
struct Player : TestGrid {
    explicit Player(const Song& song)
    {
        REQUIRE(context.workspace.openSong(song).ok());
        settle();
        context.workspace.togglePlay();
    }

    void play(int frames)
    {
        const auto more = hear(frames);
        heard.insert(heard.end(), more.begin(), more.end());
    }
    void pressPenAndDragUp(SlotPosition slot, float pixels)
    {
        pressPen(slot);
        finger.dragTo(centreOf(slot).translated(0, -pixels));
    }
    void turnWheel(SlotPosition slot)
    {
        context.workspace.select(SlotRect::single(slot));
        constexpr float notch = 60.0f / 256.0f;
        finger.turnWheel(centreOf(slot),
                         {.deltaX = 0, .deltaY = notch, .isReversed = false, .isSmooth = true, .isInertial = false});
    }
    void dragEditedNote()
    {
        finger.press(centreOf(edited));
        play(500);
        finger.dragTo(centreOf({track, 17}));
        play(500);
        finger.release();
    }
    static void waitForABeat()
    {
        juce::Timer::callPendingTimersSynchronously();
        test::letTimeGoBy(600); // It lasts 500 ms.
    }

    std::vector<float> heard;
};

struct EditingPlayer : Player {
    explicit EditingPlayer(double volumeOfEdited) : Player(songToEdit(volumeOfEdited))
    {
        context.toggles.set(Toggle::hearStep, true);
        context.workspace.select(SlotRect::single(edited));
        context.workspace.transpose(1); // So that there is something to undo.
        settle();
    }
};

// What the song sounds like when nobody touches it.
std::vector<float> untouched(const Song& song, std::size_t frames)
{
    Player player{song};
    player.play(static_cast<int>(frames));
    return player.heard;
}

float loudestDifference(const std::vector<float>& one, const std::vector<float>& other, std::size_t from,
                        std::size_t to)
{
    float loudest = 0;
    for (auto frame = from; frame < to; ++frame)
        loudest = std::max(loudest, std::abs(one[frame] - other[frame]));
    return loudest;
}

struct Edit {
    std::string name;
    bool isHeard;
    std::function<void(Player&)> make; // Takes less than a step of sound.
};

const std::vector<Edit>& edits()
{
    static const std::vector<Edit> all{
        {"a click", true,
         [](Player& t) {
             t.finger.press(t.centreOf(edited));
             t.play(1000);
             t.finger.release();
         }},
        {"a double click", true,
         [](Player& t) {
             t.tap(edited);
             t.play(500);
             t.finger.press(t.centreOf(edited), 200);
             t.play(500);
             t.finger.release();
         }},
        {"a move", true, [](Player& t) { t.dragEditedNote(); }},
        {"a copy by a drag", true,
         [](Player& t) {
             t.context.workspace.setDragAction(DragAction::copy);
             t.dragEditedNote();
         }},
        {"a move of a block", true,
         [](Player& t) {
             t.context.workspace.select({.track = track - 1, .step = 13, .tracks = 2, .steps = 3});
             t.dragEditedNote();
         }},
        {"a pitch drag", true,
         [](Player& t) {
             t.pressPenAndDragUp(edited, 20);
             t.play(500);
             t.finger.dragTo(t.centreOf(edited).translated(0, -50));
             t.play(500);
             t.finger.release();
         }},
        {"Escape during a pitch drag", true,
         [](Player& t) {
             t.pressPenAndDragUp(edited, 20);
             t.play(500);
             t.type(KeyPress{KeyPress::escapeKey});
             t.finger.release();
         }},
        {"the wheel", true,
         [](Player& t) {
             for (int notch = 0; notch < 3; ++notch) {
                 t.turnWheel(edited);
                 t.play(500);
             }
             t.finger.leave();
         }},
        {"a copy placed with a right click", true,
         [](Player& t) {
             t.pressRight(emptySlot);
             t.finger.release();
             t.play(500);
         }},
        {"Undo", false, [](Player& t) { t.context.workspace.undo(); }},
        {"Undo and Redo", false,
         [](Player& t) {
             t.context.workspace.undo();
             t.play(500);
             t.context.workspace.redo();
         }},
        {"Clear", false, [](Player& t) { t.context.workspace.clear(); }},
        {"Cut and Paste", false,
         [](Player& t) {
             t.context.workspace.cut();
             t.play(500);
             t.context.workspace.paste();
         }},
        {"+1", false, [](Player& t) { t.context.workspace.transpose(1); }},
        {"the velocity slider", false, [](Player& t) { t.context.workspace.setVelocity(Velocity{60}); }},
        {"Glide", false, [](Player& t) { t.context.workspace.setGlideAtCursor(true); }},
        {"Stop note", false, [](Player& t) { t.context.workspace.enterStop(); }},
        {"Set notes", false, [](Player& t) { t.context.workspace.setInstrumentOfNotes(); }},
        {"a Step button", false, [](Player& t) { t.context.workspace.letGo(t.context.workspace.pressStep(1)); }},
        {"an arrow key", false, [](Player& t) { t.context.workspace.stepBack(); }},
    };
    return all;
}
} // namespace

TEST_CASE("while the song plays, no edit in the grid changes a sample of the song's own notes")
{
    for (const auto& edit : edits()) {
        CAPTURE(edit.name);
        EditingPlayer t{0}; // The edited note is silent, so only what the edit does to the others is heard.
        t.play(2 * oneStep);
        edit.make(t);
        t.play(40 * oneStep);
        const bool isSame = t.heard == untouched(t.context.editor.song(), t.heard.size());
        CHECK(isSame);
    }
}

TEST_CASE("while the song plays, an edit is heard beside the long note on its track, which goes on")
{
    for (const auto& edit : edits()) {
        if (!edit.isHeard)
            continue;
        CAPTURE(edit.name);
        EditingPlayer t{1};
        t.play(2 * oneStep);
        const auto before = t.heard.size();
        edit.make(t);
        const auto after = t.heard.size();
        t.waitForABeat();
        t.play(3 * oneStep); // Time to fade out. The long note sounds on after it.
        const auto faded = t.heard.size();
        t.play(38 * oneStep);

        const auto song = untouched(t.context.editor.song(), t.heard.size());
        CHECK(loudestDifference(t.heard, song, before, after) > silent);
        CHECK(loudestDifference(t.heard, song, faded, t.heard.size()) == 0);
        const std::vector<float> silence(song.size());
        CHECK(loudestDifference(song, silence, faded, faded + oneStep) > silent);
    }
}

namespace {
// Nothing sounds in the first 28 steps but what the grid lets hear.
struct QuietPlayer : Player {
    QuietPlayer() : Player(quietSong())
    {
        play(oneStep);
        REQUIRE(listen(1000) < silent);
    }
    static Song quietSong()
    {
        auto song = songWithFourPatterns();
        song.patterns.front().at(late) = Note{.pitch = Pitch{60}};
        return song;
    }
    void hold() { finger.press(centreOf(late)); }
    void dragPitch() { pressPenAndDragUp(late, 20); }

    static constexpr SlotPosition late{track, 28};
};
} // namespace

TEST_CASE("no note of the grid hangs when its press ends in another way while the song plays")
{
    struct Case {
        std::string whatHappens;
        std::function<void(QuietPlayer&)> happen;
    };
    juce::Component otherWindow;
    const auto cases = {
        Case{"the release", [](auto& t) { t.finger.release(); }},
        Case{"Escape", [](auto& t) { t.type(KeyPress{KeyPress::escapeKey}); }},
        Case{"another app comes to the front", [](auto& t) { t.grid.globalFocusChanged(nullptr); }},
        Case{"another window comes to the front", [&](auto& t) { t.grid.globalFocusChanged(&otherWindow); }},
        Case{"the release is lost", [](auto& t) { t.finger.moveWithNothingPressed(t.centreOf({0, 0})); }},
        Case{"Stop", [](auto& t) { t.context.workspace.togglePlay(); }},
        Case{"Stop and Play",
             [](auto& t) {
                 t.context.workspace.togglePlay();
                 t.context.workspace.togglePlay();
             }},
        Case{"another song is opened",
             [](auto& t) { REQUIRE(t.context.workspace.openSong(QuietPlayer::quietSong()).ok()); }},
        Case{"another column comes on screen", [](auto& t) { t.context.workspace.showPlace(t.addColumn()); }},
    };
    for (const auto& begin : {&QuietPlayer::hold, &QuietPlayer::dragPitch})
        for (const auto& [whatHappens, happen] : cases) {
            CAPTURE(whatHappens);
            QuietPlayer t;
            (t.*begin)();
            REQUIRE(t.isSounding());
            happen(t);
            CHECK_FALSE(t.isSounding());
        }
}

TEST_CASE("while the song plays, Stop and another song also end the sound of the wheel and of a placed copy")
{
    for (const bool opensSong : {false, true})
        for (const bool isWheel : {false, true}) {
            CAPTURE(opensSong);
            CAPTURE(isWheel);
            QuietPlayer t;
            if (isWheel) {
                t.turnWheel(QuietPlayer::late);
            } else {
                t.context.workspace.select(SlotRect::single(QuietPlayer::late));
                t.pressRight(emptySlot);
                t.finger.release();
            }
            REQUIRE(t.listen(2000) > silent);
            if (opensSong)
                REQUIRE(t.context.workspace.openSong(QuietPlayer::quietSong()).ok());
            else
                t.context.workspace.togglePlay();
            CHECK_FALSE(t.isSounding());
        }
}

TEST_CASE("a note that is held when the song ends by itself sounds on, and ends with the release")
{
    for (const auto& begin : {&QuietPlayer::hold, &QuietPlayer::dragPitch}) {
        QuietPlayer t;
        t.put({0, 0}, PatternBreak{}); // Nothing is left to play, so the song ends after this step.
        (t.*begin)();
        t.play(2 * oneStep);
        REQUIRE_FALSE(t.context.workspace.isPlaying());
        CHECK(t.isSounding());
        t.finger.release();
        CHECK_FALSE(t.isSounding());
    }
}

TEST_CASE("a pitch drag that goes on after Stop is heard, and ends with the release")
{
    QuietPlayer t;
    t.dragPitch();
    REQUIRE(t.isSounding());
    t.context.workspace.togglePlay();
    REQUIRE_FALSE(t.isSounding());
    t.finger.dragTo(t.centreOf(QuietPlayer::late).translated(0, -60));
    CHECK(t.isSounding());
    t.finger.release();
    CHECK_FALSE(t.isSounding());
}
