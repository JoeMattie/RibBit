#include "ExamplePatterns.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>

using namespace iconsequence;
using test::TestGrid;

namespace {
constexpr SlotPosition pressed{3, 20};
constexpr int songNote = 8, songStop = 16; // On the track of the pressed note.
constexpr int stepFrames = 5513;           // At 120 beats per minute.
constexpr float silent = 0.001f;

// It has played its first two steps. The other tracks sound all the time.
struct PlayingGrid : TestGrid {
    explicit PlayingGrid(Volume volumeOfTrack = Volume{80})
    {
        auto song = context.editor.song();
        song.tracks.at(pressed.track).volume = volumeOfTrack;
        SlotGrid slots;
        slots.at(pressed) = Note{.pitch = Pitch{72}};
        slots.at({pressed.track, songNote}) = Note{.pitch = Pitch{60}};
        slots.at({pressed.track, songStop}) = Stop{};
        slots.at({0, 0}) = Note{.pitch = Pitch{48}};
        slots.at({5, 1}) = Note{.pitch = Pitch{55}};
        slots.at({5, 9}) = Note{.pitch = Pitch{57}};
        test::fillColumn(song, 0, slots);
        REQUIRE(context.editor.open(song).ok());
        context.workspace.togglePlay();
        playSteps(2);
    }

    std::vector<float> playSteps(int steps) { return hear(steps * stepFrames); }
    float loudestOnTrackIn(int steps)
    {
        context.engine.takeLevels();
        playSteps(steps);
        return context.engine.takeLevels().tracks.at(pressed.track);
    }
    void press() { finger.press(centreOf(pressed)); }
};

// Without printing hundreds of thousands of samples when it fails.
bool areSame(const std::vector<float>& one, const std::vector<float>& other)
{
    return one == other;
}
} // namespace

TEST_CASE("while the song plays, a pressed note sounds on its own track until it is let go")
{
    PlayingGrid t;
    CHECK(t.loudestOnTrackIn(1) == 0);
    t.press();
    CHECK(t.loudestOnTrackIn(1) > silent);
    CHECK(t.loudestOnTrackIn(1) > silent);
    t.finger.release();
    t.playSteps(1); // The fade-out.
    CHECK(t.loudestOnTrackIn(1) < silent);
}

TEST_CASE("while the song plays, a pressed note changes no sample of the other tracks")
{
    constexpr Volume none{0}; // So only the other tracks are heard.
    PlayingGrid untouched{none}, t{none};
    t.press();
    const auto song = untouched.playSteps(2);
    CHECK(test::loudest(song) > silent);
    CHECK(areSame(t.playSteps(2), song));
    t.finger.release();
    CHECK(areSame(t.playSteps(32), untouched.playSteps(32)));
}

TEST_CASE("a pressed note sounds on beside the song's next note or stop, and leaves no trace after its release")
{
    for (const auto next : {songNote, songStop}) {
        CAPTURE(next);
        PlayingGrid untouched, t;
        const auto stepsBefore = next - 4; // Two have played, and two are for the pressed note alone.
        untouched.playSteps(stepsBefore + 4);
        t.playSteps(stepsBefore);
        t.press();
        t.playSteps(4);
        CHECK_FALSE(areSame(t.playSteps(1), untouched.playSteps(1)));
        t.finger.release();
        for (auto* grid : {&untouched, &t})
            grid->playSteps(3); // The fade-out of the pressed note.
        CHECK(areSame(t.playSteps(32), untouched.playSteps(32)));
    }
}

TEST_CASE("while the song plays, a pressed note is silent with Hear tap off")
{
    PlayingGrid untouched, t;
    t.context.toggles.set(Toggle::hearTappedNote, false);
    t.press();
    CHECK(areSame(t.playSteps(2), untouched.playSteps(2)));
    t.finger.release();
    CHECK(areSame(t.playSteps(32), untouched.playSteps(32)));
}

TEST_CASE("while the song plays, a pressed note is let go when the drag begins")
{
    PlayingGrid t;
    t.press();
    REQUIRE(t.loudestOnTrackIn(1) > silent);
    t.finger.dragTo(t.centreOf({pressed.track, pressed.step + 1}));
    t.playSteps(1); // The fade-out.
    CHECK(t.loudestOnTrackIn(1) < silent);
}

TEST_CASE("the song plays a note that was held or moved, each time the playhead passes it")
{
    struct Case {
        std::string whatHappens;
        std::function<void(PlayingGrid&)> happen;
    };
    for (const auto& [whatHappens, happen] : {
             Case{"held", [](auto& t) { t.finger.release(); }},
             Case{"moved to another slot", [](auto& t) { t.finger.dragTo(t.centreOf({5, 9})); }},
         }) {
        CAPTURE(whatHappens);
        PlayingGrid untouched, t;
        t.press();
        for (auto* grid : {&untouched, &t})
            grid->playSteps(1);
        happen(t);
        for (auto* grid : {&untouched, &t})
            grid->playSteps(songStop); // The pressed note has faded out by then.
        for (int round = 0; round < 3; ++round)
            CHECK(areSame(t.playSteps(32), untouched.playSteps(32)));
    }
}
