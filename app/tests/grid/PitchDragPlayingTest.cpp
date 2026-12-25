#include "TestGrid.h"

#include <doctest/doctest.h>

#include <cmath>
#include <functional>
#include <string>

using namespace iconsequence;
using juce::KeyPress;
using test::TestGrid;

namespace {
constexpr SlotPosition dragged{3, 4};
constexpr float oneSemitone = 8.0f;
constexpr double framesPerSecond = 44100;
constexpr int twoSteps = 11025, oneRound = 16 * twoSteps; // At 120 beats per minute.

// The dragged note, a stop that ends it, and a long note on another track.
Song songWith(const Slot& slot)
{
    auto song = makeNewSong();
    auto& pattern = song.patterns.front();
    pattern.at(dragged) = slot;
    pattern.at({dragged.track, dragged.step + 6}) = Stop{};
    pattern.at({0, 0}) = Note{.pitch = Pitch{48}};
    return song;
}

Song songWithPitch(int pitch)
{
    return songWith(Note{.pitch = Pitch{pitch}});
}

struct SongGrid : TestGrid {
    explicit SongGrid(const Song& song) { open(song); }

    void open(const Song& song)
    {
        REQUIRE(context.workspace.openSong(song).ok());
        settle();
    }
    void dragUp(float semitones) { finger.dragTo(centreOf(dragged).translated(0, -semitones * oneSemitone)); }
    void type(int key) { TestGrid::type(KeyPress{key}); }
};

// It plays, and the pitch of its note has been dragged from 60 to 72.
struct DraggingGrid : SongGrid {
    DraggingGrid() : SongGrid(songWithPitch(60))
    {
        context.workspace.togglePlay();
        hear(twoSteps);
        pressRight(dragged);
        dragUp(12.2f);
    }
};

// Without printing hundreds of thousands of samples when it fails.
bool areSame(const std::vector<float>& one, const std::vector<float>& other)
{
    return one == other;
}

// Listens for one step. Only for one note at a time.
bool soundsAtPitch(TestGrid& t, int pitch)
{
    const auto hertz = 261.63 * std::pow(2, (pitch - 60) / 12.0);
    const auto swings = test::upwardSwings(t.hear(twoSteps / 2));
    return swings == doctest::Approx(hertz * twoSteps / 2 / framesPerSecond).epsilon(0.05);
}

// Whether Play sounds like this song in a grid that nobody has touched.
bool playsLike(TestGrid& t, const Song& song)
{
    SongGrid untouched{song};
    if (t.context.workspace.isPlaying())
        t.context.workspace.togglePlay();
    for (auto* grid : {&t, static_cast<TestGrid*>(&untouched)}) {
        grid->hear(oneRound); // Everything fades out.
        grid->context.workspace.togglePlay();
    }
    return areSame(t.hear(oneRound), untouched.hear(oneRound));
}
} // namespace

TEST_CASE("while the song plays, each new pitch of a drag sounds at once, also when another pattern plays")
{
    for (const auto playsOtherPattern : {false, true}) {
        CAPTURE(playsOtherPattern);
        auto song = songWithPitch(60);
        song.patterns.front().at({0, 0}) = Empty{}; // So only the dragged note is heard.
        SongGrid t{song};
        const auto other = t.addPattern();
        t.context.workspace.togglePlay();
        t.hear(7 * twoSteps); // The song's own note is over.
        t.pressRight(dragged);
        if (playsOtherPattern)
            t.playUntilHeard(other);
        REQUIRE(t.context.workspace.isPlayheadShown() == !playsOtherPattern);

        for (const auto semitones : {12, 24, 7, 0}) {
            CAPTURE(semitones);
            t.dragUp(static_cast<float>(semitones) + 0.2f);
            t.hear(twoSteps / 2); // The pitch before fades out.
            CHECK(soundsAtPitch(t, 60 + semitones));
        }
        t.finger.release();
        t.hear(twoSteps / 2);
        CHECK(t.listen(1000) < 0.001f);
    }
}

TEST_CASE("the last pitch of a drag sounds on in the next pattern of a group, until it is let go")
{
    auto song = songWithPitch(60);
    song.patterns.front().at({0, 0}) = Empty{};
    song.patterns.push_back({.id = PatternId{7}});
    song.patterns.back().at({dragged.track, 8}) = Note{.pitch = Pitch{55}};
    song.order.push_back(PatternId{7});
    SongGrid t{song};
    t.context.workspace.setGroup(PlaceRange{0, 1});
    t.context.workspace.setLooping(true);
    t.context.workspace.togglePlay();
    t.hear(7 * twoSteps);
    t.pressRight(dragged);
    t.dragUp(12.2f);
    t.hear(oneRound - 7 * twoSteps + 3 * twoSteps);
    REQUIRE(t.context.heard.heard().position.pattern == PatternId{7});
    CHECK(soundsAtPitch(t, 72));
    t.finger.release();
    t.hear(3 * twoSteps);
    CHECK(soundsAtPitch(t, 55)); // The pattern's own note.
}

TEST_CASE("the song plays a dragged note at the pitch it has when the playhead gets there")
{
    SongGrid t{songWithPitch(60)};
    t.context.workspace.togglePlay();
    t.hear(8 * twoSteps);
    t.pressRight(dragged);
    int rounds = 0;
    for (const auto semitones : {12, -5, 3}) {
        CAPTURE(semitones);
        t.dragUp(static_cast<float>(semitones) + (semitones < 0 ? -0.2f : 0.2f));
        t.hear(8 * twoSteps);
        t.context.workspace.letGoOfNotes(); // So that only the song is heard. The drag goes on.
        ++rounds;

        SongGrid untouched{songWithPitch(60 + semitones)};
        untouched.context.workspace.togglePlay();
        for (int half = 0; half < 2 * rounds; ++half)
            untouched.hear(8 * twoSteps);
        for (auto* grid : {&t, &untouched})
            grid->hear(4 * twoSteps); // The note starts, and the one that was tried out fades.
        CHECK(areSame(t.hear(4 * twoSteps), untouched.hear(4 * twoSteps)));
    }
}

TEST_CASE("while the song plays, dragging a pitch changes no sample of the other tracks")
{
    auto song = songWithPitch(60);
    song.tracks.at(dragged.track).volume = Volume{0};
    SongGrid untouched{song}, t{song};
    for (auto* grid : {&untouched, &t})
        grid->context.workspace.togglePlay();
    t.pressRight(dragged);
    for (const auto semitones : {1.2f, 5.2f, -7.2f}) {
        t.dragUp(semitones);
        const auto heard = untouched.hear(3 * twoSteps);
        CHECK(test::loudest(heard) > 0.001f);
        CHECK(areSame(t.hear(3 * twoSteps), heard));
    }
}

TEST_CASE("the open song stays as it is until the release, which is one step to undo")
{
    SongGrid t{songWithPitch(60)};
    auto& editor = t.context.editor;
    const auto before = editor.snapshot();
    editor.markSaved();
    int changes = 0;
    editor.onChange = [&, tellTheApp = editor.onChange] {
        ++changes;
        tellTheApp();
    };
    t.context.workspace.togglePlay();
    t.pressRight(dragged);
    for (const auto semitones : {1.2f, 2.2f, 5.2f, 12.2f}) {
        t.dragUp(semitones);
        t.hear(4 * twoSteps);
    }
    CHECK(editor.snapshot() == before); // What is saved, exported and kept for a crash comes from here.
    CHECK(changes == 0);
    CHECK_FALSE(editor.canUndo());
    CHECK_FALSE(editor.hasUnsavedChanges());

    t.finger.release();
    CHECK(changes == 1);
    CHECK(playsLike(t, songWithPitch(72)));
    t.context.workspace.undo();
    CHECK_FALSE(editor.canUndo());
    CHECK(playsLike(t, songWithPitch(60)));
}

TEST_CASE("the song plays the old pitch again when a drag ends without a release")
{
    struct Case {
        std::string whatHappens;
        std::function<void(DraggingGrid&)> happen;
    };
    for (const auto& [whatHappens, happen] : {
             Case{"Escape", [](auto& t) { t.type(KeyPress::escapeKey); }},
             Case{"Escape after Stop",
                  [](auto& t) {
                      t.context.workspace.togglePlay();
                      t.type(KeyPress::escapeKey);
                  }},
             Case{"the release is lost", [](auto& t) { t.finger.moveWithNothingPressed(t.centreOf({0, 0})); }},
             Case{"the next press begins", [](auto& t) { t.finger.press(t.centreOf({7, 31})); }},
             Case{"another app comes to the front", [](auto& t) { t.grid.globalFocusChanged(nullptr); }},
             Case{"another pattern comes on screen",
                  [](auto& t) { t.context.workspace.showPattern(t.addPattern(), std::nullopt); }},
         }) {
        CAPTURE(whatHappens);
        DraggingGrid t;
        REQUIRE(playsLike(t, songWithPitch(72)));
        const auto pattern = t.pattern();
        happen(t);
        CHECK(t.context.editor.song().patterns.front() == pattern);
        t.context.workspace.showPattern(pattern.id, 0);
        CHECK(playsLike(t, songWithPitch(60)));
    }
}

TEST_CASE("an edit or Undo from elsewhere during a drag leaves the dragged pitch to the song until the drag ends")
{
    DraggingGrid t;
    t.context.workspace.transpose(0);
    t.put(dragged, Note{.pitch = Pitch{50}});
    CHECK(playsLike(t, songWithPitch(72)));
    t.context.workspace.undo();
    CHECK(playsLike(t, songWithPitch(72)));
    t.context.workspace.redo();
    t.type(KeyPress::escapeKey);
    CHECK(playsLike(t, songWithPitch(50)));
}

TEST_CASE("a note that is deleted during the drag stays silent")
{
    DraggingGrid t;
    t.put(dragged, Empty{});
    CHECK(playsLike(t, songWith(Empty{})));
    t.dragUp(5.2f);
    CHECK(playsLike(t, songWith(Empty{})));
    t.finger.release();
    CHECK(playsLike(t, songWith(Empty{})));
}

TEST_CASE("another song that is opened during the drag keeps its own pitch")
{
    DraggingGrid t;
    const auto other = songWithPitch(50);
    t.open(other);
    CHECK(playsLike(t, other));
    t.dragUp(5.2f);
    t.finger.release();
    CHECK(t.context.editor.song() == other);
    CHECK(playsLike(t, other));
}
