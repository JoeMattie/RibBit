#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <random>
#include <vector>

using namespace iconsequence;

namespace {

constexpr PatternId patternIds[] = {PatternId{1}, PatternId{2}, PatternId{3}};

/// Makes the same choices on every computer, so a failure can be repeated from its seed.
class Dice {
public:
    explicit Dice(unsigned seed) : generator(seed) {}

    int between(int lowest, int highest)
    {
        return lowest + static_cast<int>(generator() % static_cast<unsigned>(highest - lowest + 1));
    }
    bool oneIn(int chances) { return between(1, chances) == 1; }

private:
    std::mt19937 generator;
};

Slot anySlot(Dice& dice)
{
    switch (dice.between(0, 6)) {
    case 0:
    case 1: return Empty{};
    case 2: return Stop{};
    case 3: return PatternBreak{};
    default:
        return Note{.pitch = Pitch{dice.between(Pitch::lowest, Pitch::highest)},
            .instrument = InstrumentNumber{dice.between(1, 4)},
            .velocity = Velocity{dice.between(1, 127)},
            .glide = dice.oneIn(2)};
    }
}

SlotPosition anyPosition(Dice& dice)
{
    return {dice.between(0, trackCount - 1), dice.between(0, stepCount - 1)};
}

SlotRect anyRect(Dice& dice)
{
    return SlotRect::spanning(anyPosition(dice), anyPosition(dice));
}

SlotDistance anyDistance(Dice& dice)
{
    return {dice.between(-trackCount, trackCount), dice.between(-stepCount, stepCount)};
}

Gaps anyGaps(Dice& dice)
{
    return dice.oneIn(2) ? Gaps::keep : Gaps::erase;
}

SlotBlock anyBlock(Dice& dice)
{
    SlotBlock block{.tracks = dice.between(1, trackCount), .steps = dice.between(1, stepCount), .slots = {}};
    for (int count = block.tracks * block.steps; count > 0; --count)
        block.slots.push_back(anySlot(dice));
    return block;
}

/// Three full patterns and three instruments, of which the second is a drum.
Song busySong(Dice& dice)
{
    Song song = makeNewSong();
    song.instruments.resize(3);
    song.instruments.at(1).isDrum = true;
    song.patterns.resize(std::size(patternIds));
    song.order.assign(std::begin(patternIds), std::end(patternIds));
    song.nextPatternId = PatternId{4};
    for (std::size_t index = 0; index < song.patterns.size(); ++index) {
        song.patterns[index].id = patternIds[index];
        for (auto& track : song.patterns[index].slots)
            for (Slot& slot : track)
                slot = anySlot(dice);
    }
    return song;
}

/// Any edit of the slots or the song's settings. Now and then it is one that must be refused.
Command anyEdit(Dice& dice)
{
    const PatternId pattern = dice.oneIn(30) ? PatternId{99} : patternIds[dice.between(0, 2)];
    SlotRect rect = anyRect(dice);
    if (dice.oneIn(30))
        rect.steps = stepCount + 1;

    switch (dice.between(0, 12)) {
    case 0: return clearSlots(pattern, rect);
    case 1: return cutSlots(pattern, rect);
    case 2: return pasteSlots(pattern, anyPosition(dice), anyBlock(dice), {.gaps = anyGaps(dice)});
    case 3: return moveSlots(pattern, rect, anyDistance(dice), {.gaps = anyGaps(dice)});
    case 4: return transposeSlots(pattern, rect, dice.between(-5, 5), {.includeDrums = dice.oneIn(2)});
    case 5: return rotateSlots(pattern, rect, dice.between(-40, 40));
    case 6: return setVelocity(pattern, rect, Velocity{dice.between(1, 127)});
    case 7: return setGlide(pattern, rect, dice.oneIn(2));
    case 8: return setInstrumentOfNotes(pattern, rect, InstrumentNumber{dice.between(1, 4)});
    case 9: return setTempo(Tempo{dice.between(Tempo::lowest, Tempo::highest)});
    case 10: return setShuffle(Shuffle{dice.between(Shuffle::lowest, Shuffle::highest)});
    default: return setSlot(pattern, anyPosition(dice), anySlot(dice));
    }
}

/// The pattern that an edit should give, when slotAfter says what each of its slots should then hold.
template <typename SlotAfter>
Pattern patternWhere(const Pattern& before, SlotAfter slotAfter)
{
    Pattern after = before;
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            after.at({track, step}) = slotAfter(SlotPosition{track, step});
    return after;
}

bool isEmpty(const Slot& slot)
{
    return std::holds_alternative<Empty>(slot);
}

} // namespace

// The checks below ask of every slot in the grid, "what should be here now?", which is the opposite
// way round from the commands. A mistake would have to be made twice to go unnoticed.

TEST_CASE("random moves put every slot where it belongs")
{
    Dice dice{1};
    for (int round = 0; round < 500; ++round) {
        CAPTURE(round);
        Editor editor{busySong(dice)};
        const Pattern before = editor.song().patterns.at(0);
        const SlotRect rect = anyRect(dice);
        const SlotDistance wanted = anyDistance(dice);
        const SlotDistance moved = limitToGrid(rect, wanted);
        const Gaps gaps = anyGaps(dice);
        REQUIRE(editor.apply(moveSlots(before.id, rect, wanted, {.gaps = gaps})).ok());

        const Pattern expected = patternWhere(before, [&](SlotPosition here) -> Slot {
            const SlotPosition source{here.track - moved.tracks, here.step - moved.steps};
            if (rect.contains(source) && (gaps == Gaps::erase || !isEmpty(before.at(source))))
                return before.at(source);
            return rect.contains(here) ? Slot{Empty{}} : before.at(here);
        });
        CHECK(editor.song().patterns.at(0) == expected);
    }
}

TEST_CASE("random pastes put every slot where it belongs")
{
    Dice dice{2};
    for (int round = 0; round < 500; ++round) {
        CAPTURE(round);
        Editor editor{busySong(dice)};
        const Pattern before = editor.song().patterns.at(0);
        const Pattern source = editor.song().patterns.at(1);
        const SlotRect copied = anyRect(dice);
        const SlotPosition topLeft = anyPosition(dice);
        const Gaps gaps = anyGaps(dice);
        REQUIRE(editor.apply(pasteSlots(before.id, topLeft, copySlots(source, copied), {.gaps = gaps})).ok());

        const Pattern expected = patternWhere(before, [&](SlotPosition here) -> Slot {
            const SlotPosition from{copied.track + here.track - topLeft.track, copied.step + here.step - topLeft.step};
            if (copied.contains(from) && (gaps == Gaps::erase || !isEmpty(source.at(from))))
                return source.at(from);
            return before.at(here);
        });
        CHECK(editor.song().patterns.at(0) == expected);
    }
}

TEST_CASE("random rotations put every slot where it belongs")
{
    Dice dice{3};
    for (int round = 0; round < 500; ++round) {
        CAPTURE(round);
        Editor editor{busySong(dice)};
        const Pattern before = editor.song().patterns.at(0);
        const SlotRect rect = anyRect(dice);
        const int steps = dice.between(-70, 70);
        REQUIRE(editor.apply(rotateSlots(before.id, rect, steps)).ok());

        const Pattern expected = patternWhere(before, [&](SlotPosition here) -> Slot {
            if (!rect.contains(here))
                return before.at(here);
            const int column = here.step - rect.step - steps;
            const int wrapped = (column % rect.steps + rect.steps) % rect.steps;
            return before.at({here.track, rect.step + wrapped});
        });
        CHECK(editor.song().patterns.at(0) == expected);
    }
}

TEST_CASE("undoing a long run of random edits gives back the first song, and redoing gives back the last")
{
    for (unsigned seed = 10; seed < 20; ++seed) {
        CAPTURE(seed);
        Dice dice{seed};
        constexpr int edits = 1500;
        Editor editor{busySong(dice), {.mostUndoSteps = edits}};
        std::vector<Song> songs{editor.song()};
        int refusals = 0;
        for (int edit = 0; edit < edits; ++edit) {
            const auto before = editor.snapshot();
            const Status status = editor.apply(anyEdit(dice));
            if (!status.ok()) {
                ++refusals;
                REQUIRE(editor.snapshot() == before);
            } else if (editor.snapshot() != before) {
                songs.push_back(editor.song());
            }
        }
        CHECK(refusals > 50);
        CHECK(songs.size() > 1000);

        for (std::size_t step = songs.size() - 1; step > 0; --step) {
            REQUIRE(editor.song() == songs[step]);
            REQUIRE(editor.undo().has_value());
        }
        CHECK(editor.song() == songs.front());
        CHECK_FALSE(editor.canUndo());

        for (std::size_t step = 0; step + 1 < songs.size(); ++step) {
            REQUIRE(editor.song() == songs[step]);
            REQUIRE(editor.redo().has_value());
        }
        CHECK(editor.song() == songs.back());
        CHECK_FALSE(editor.canRedo());
    }
}

TEST_CASE("edits, drags, undo and redo in any order keep the history straight")
{
    for (unsigned seed = 30; seed < 40; ++seed) {
        CAPTURE(seed);
        Dice dice{seed};
        Editor editor{busySong(dice), {.mostUndoSteps = 5000}};

        // The history as it should be: every song so far, and which of them is open.
        std::vector<Song> songs{editor.song()};
        std::size_t open = 0;
        for (int turn = 0; turn < 1500; ++turn) {
            if (dice.oneIn(4)) {
                REQUIRE(editor.undo().has_value() == (open > 0));
                open -= open > 0 ? 1 : 0;
            } else if (dice.oneIn(4)) {
                const bool canRedo = open + 1 < songs.size();
                REQUIRE(editor.redo().has_value() == canRedo);
                open += canRedo ? 1 : 0;
            } else {
                const bool drag = dice.oneIn(4);
                if (drag)
                    editor.beginGroup();
                bool changed = false;
                for (int edit = drag ? dice.between(0, 6) : 1; edit > 0; --edit) {
                    const auto before = editor.snapshot();
                    const Status status = editor.apply(anyEdit(dice));
                    changed = changed || editor.snapshot() != before;
                    REQUIRE((status.ok() || editor.snapshot() == before));
                }
                if (drag)
                    editor.endGroup();
                if (changed)
                    songs.resize(open + 1);
                if (editor.song() != songs[open]) {
                    songs.push_back(editor.song());
                    ++open;
                }
            }
            REQUIRE(editor.song() == songs[open]);
            REQUIRE(editor.canUndo() == (open > 0));
            REQUIRE(editor.canRedo() == (open + 1 < songs.size()));
        }
    }
}
